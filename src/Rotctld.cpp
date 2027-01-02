#include <Arduino.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <WiFi.h>
#include <math.h>
#include <string>

#include <globals.h>
#include <Rotctld.h>
#include <RotctlProtocol.h>
#include <RotorController.h>    // Exposes Global: rotor_ctrl
#include <RotorSocket.h>        // Exposes Global: websocket
#include <RotorServer.h>        // Exposes Global: rotor_server
#include <PositionLock.h>

#define ROTCTLD_PREFS_KEY "rotctldPrefs"
#define ROTCTLD_MAX_CLIENTS 4
#define ROTCTLD_MAX_LINE_LENGTH 128
#define ROTCTLD_DEFAULT_PORT 4533
#define ROTCTLD_ROT_MODEL 2         // Hamlib NET rotctl

using namespace RotctlProtocol;

namespace Rotctld {
    Config config;

    Preferences rotctld_prefs;
    WiFiServer server(ROTCTLD_DEFAULT_PORT, ROTCTLD_MAX_CLIENTS);
    bool started = false;           // begin() was called (station mode)
    bool listening = false;
    bool restart_pending = false;   // Config changed -> restart server in loop()

    struct Client {
        WiFiClient socket;
        std::string buffer;         // Received data up to the next line end
        unsigned long last_ms = 0;  // Time of last received data
        bool active = false;
    };

    Client clients[ROTCTLD_MAX_CLIENTS];

    // => Azimuth limits, the rotation range set in the web UI
    float minAz() {
        return (float) rotor_ctrl.getMinAngle();
    }
    float maxAz() {
        return (float) rotor_ctrl.getMaxAngle();
    }
    // => Elevation limits, 0 to 90 without elevation rotor (any elevation accepted)
    bool hasElevation() {
        return elev_ctrl.isEnabled();
    }
    float minEl() {
        return hasElevation() ? (float) elev_ctrl.getMinAngle() : 0.0f;
    }
    float maxEl() {
        return hasElevation() ? (float) elev_ctrl.getMaxAngle() : 90.0f;
    }
    int manual_owner = -1;          // Client that started a manual rotation (move), -1: none
    int el_manual_owner = -1;       // Same for the elevation rotor
    uint8_t client_count_prev = 0;

    // ******
    // Config
    // ******

    // => Load config from PREFS
    void loadConfig() {
        if (rotctld_prefs.begin(ROTCTLD_PREFS_KEY, true)) {
            config.enabled = rotctld_prefs.getBool("enabled", false);
            config.port = rotctld_prefs.getUShort("port", ROTCTLD_DEFAULT_PORT);
            config.allow_control = rotctld_prefs.getBool("control", true);
            config.park_az = rotctld_prefs.getFloat("parkAz", 0.0f);
            config.park_el = rotctld_prefs.getFloat("parkEl", 0.0f);
            rotctld_prefs.end();
        }
        if (config.port == 0) {
            config.port = ROTCTLD_DEFAULT_PORT;
        }
        // Rotor settings are not loaded yet -> check against the highest possible range,
        // park() checks the current range.
        if (isnan(config.park_az) || config.park_az < rot_min_angle_min || config.park_az > rot_max_angle_max) {
            config.park_az = 0.0f;
        }
        if (isnan(config.park_el) || config.park_el < el_min_angle_min || config.park_el > el_max_angle_max) {
            config.park_el = 0.0f;
        }
        Serial.print("[rotctld] ");
        if (config.enabled) {
            Serial.print("Port: ");
            Serial.print(config.port);
            Serial.println(config.allow_control ? ", control allowed." : ", read only.");
        } else {
            Serial.println("disabled.");
        }
    }

    // => Save config to PREFS
    bool saveConfig() {
        if (!rotctld_prefs.begin(ROTCTLD_PREFS_KEY, false)) {
            Serial.println("[rotctld] Error: Could not open PREFS.");
            return false;
        }
        rotctld_prefs.putBool("enabled", config.enabled);
        rotctld_prefs.putUShort("port", config.port);
        rotctld_prefs.putBool("control", config.allow_control);
        rotctld_prefs.putFloat("parkAz", config.park_az);
        rotctld_prefs.putFloat("parkEl", config.park_el);
        rotctld_prefs.end();
        return true;
    }

    // => Apply new config, save it and restart server
    bool setConfig(bool enabled, uint16_t port, bool allow_control, float park_az, float park_el) {
        if (port == 0 || port == rotor_server.config.port) {
            Serial.println("[rotctld] Error: Invalid port (0 or the web server's port).");
            return false;
        }
        if (isnan(park_az) || park_az < minAz() || park_az > maxAz()) {
            Serial.print("[rotctld] Error: Park azimuth out of range (");
            Serial.print(minAz(), 0);
            Serial.print(" to ");
            Serial.print(maxAz(), 0);
            Serial.println(").");
            return false;
        }
        // Park elevation is only checked against the range of an enabled elevation rotor
        if (isnan(park_el) || (hasElevation() && (park_el < minEl() || park_el > maxEl()))) {
            Serial.print("[rotctld] Error: Park elevation out of range (");
            Serial.print(minEl(), 0);
            Serial.print(" to ");
            Serial.print(maxEl(), 0);
            Serial.println(").");
            return false;
        }
        const bool needs_restart = enabled != config.enabled || port != config.port;
        config.enabled = enabled;
        config.port = port;
        config.allow_control = allow_control;
        config.park_az = park_az;
        config.park_el = park_el;
        if (needs_restart) {
            restart_pending = true;
        }
        return saveConfig();
    }

    // => Number of connected clients
    uint8_t clientCount() {
        uint8_t n = 0;
        for (const Client &c : clients) {
            if (c.active) {
                ++n;
            }
        }
        return n;
    }

    // => Send rotctld settings and client count to web clients
    void sendSettings() {
        String msg = MSG_ID_SETTINGS;
        msg += "|";

        StaticJsonDocument<256> doc;
        doc["rotctldEnabled"] = config.enabled;
        doc["rotctldPort"] = config.port;
        doc["rotctldControl"] = config.allow_control;
        doc["rotctldParkAz"] = config.park_az;
        doc["rotctldParkEl"] = config.park_el;
        doc["rotctldClients"] = clientCount();
        doc["rotctldListening"] = listening;

        serializeJson(doc, msg);
        websocket.textAll(msg);
    }

    // *******
    // Backend
    // *******

    // Executes the parsed commands on the rotor controller
    class RotorBackend : public Backend {
    public:
        int client_index = -1;      // Client whose commands are executed

        float getAzimuth() override {
            return rotor_ctrl.rotor.last_angle;
        }

        float getElevation() override {
            return hasElevation() ? elev_ctrl.rotor.last_angle : 0.0f;
        }

        // => Rotate elevation rotor to target, keep a running rotation to (nearly) the same target
        void rotateElevation(float el) {
            if (elev_ctrl.is_auto_rotating && fabs(elev_ctrl.auto_rotation_target - el) < 0.5f) {
                return;
            }
            el_manual_owner = -1;
            elev_ctrl.rotateTo(el, false, true);
        }

        int setPosition(float az, float el) override {
            if (!config.allow_control || PositionLock::isLocked()) {
                return RIG_EACCESS;
            }
            // Accept -180..180 as sent by some clients: map an azimuth outside
            // of the rotation range by ±360°, e.g. -90 -> 270 if the range starts at 0.
            if (az < minAz() - 0.5f && az >= -180.0f) {
                az += 360.0f;
            }
            if (az < minAz() - 0.5f || az > maxAz() + 0.5f) {
                return RIG_ELIMIT;
            }
            az = constrain(az, minAz(), maxAz());

            // Elevation, checked before anything is moved
            if (hasElevation()) {
                if (el < minEl() - 0.5f || el > maxEl() + 0.5f) {
                    return RIG_ELIMIT;
                }
                el = constrain(el, minEl(), maxEl());
            }

            // Same target as the running auto rotation (also ±360°) -> keep rotating, don't restart
            bool same_az = false;
            if (rotor_ctrl.is_auto_rotating) {
                const float diff = fmod(fabs(rotor_ctrl.auto_rotation_target - az), 360.0f);
                same_az = diff < 1.0f || diff > 359.0f;
            }
            if (!same_az) {
                manual_owner = -1;
                rotor_ctrl.rotateTo(az, true, true);
            }
            if (hasElevation()) {
                rotateElevation(el);
            }
            return RIG_OK;
        }

        int stop() override {
            // Stopping is always allowed, also in read-only mode
            manual_owner = -1;
            el_manual_owner = -1;
            rotor_ctrl.stop();
            elev_ctrl.stop();
            return RIG_OK;
        }

        int park() override {
            if (!config.allow_control || PositionLock::isLocked()) {
                return RIG_EACCESS;
            }
            // Park position may be outside of a since reduced rotation range
            if (!rotor_ctrl.isValidTarget(config.park_az) ||
                (hasElevation() && !elev_ctrl.isValidTarget(config.park_el))) {
                return RIG_ELIMIT;
            }
            manual_owner = -1;
            rotor_ctrl.rotateTo(config.park_az, true, true);
            if (hasElevation()) {
                rotateElevation(config.park_el);
            }
            return RIG_OK;
        }

        // => Start a manual rotation of one axis: dir 0 CCW / DOWN, 1 CW / UP
        void startManual(Rotor::RotorController &ctrl, uint8_t dir, int &owner) {
            // Auto rotation or other direction running -> stop first
            if (ctrl.is_rotating && (ctrl.is_auto_rotating || ctrl.direction != dir)) {
                ctrl.stop();
            }
            ctrl.startRotation(dir);
            owner = ctrl.is_rotating ? client_index : -1;
        }

        int move(int direction, int speed) override {
            if (!config.allow_control || PositionLock::isLocked()) {
                return RIG_EACCESS;
            }
            int az_dir = -1;    // 0 CCW, 1 CW
            int el_dir = -1;    // 0 DOWN, 1 UP
            switch (direction) {
                case ROT_MOVE_LEFT:       az_dir = 0; break;
                case ROT_MOVE_RIGHT:      az_dir = 1; break;
                case ROT_MOVE_UP:         el_dir = 1; break;
                case ROT_MOVE_DOWN:       el_dir = 0; break;
                case ROT_MOVE_UP_LEFT:    az_dir = 0; el_dir = 1; break;
                case ROT_MOVE_UP_RIGHT:   az_dir = 1; el_dir = 1; break;
                case ROT_MOVE_DOWN_LEFT:  az_dir = 0; el_dir = 0; break;
                case ROT_MOVE_DOWN_RIGHT: az_dir = 1; el_dir = 0; break;
                default:
                    return RIG_EINVAL;
            }
            // Without elevation rotor, the elevation part is ignored
            if (!hasElevation()) {
                if (az_dir < 0) {
                    return RIG_EINVAL;  // Elevation only, not available
                }
                el_dir = -1;
            }
            if (speed != ROT_SPEED_NOCHANGE && speed != 0 && (speed < 1 || speed > 100)) {
                return RIG_EINVAL;
            }
            if (az_dir >= 0) {
                if (speed >= 1 && speed != rotor_ctrl.max_speed) {
                    rotor_ctrl.setMaxSpeed((uint8_t) speed);
                }
                startManual(rotor_ctrl, (uint8_t) az_dir, manual_owner);
            }
            if (el_dir >= 0) {
                if (speed >= 1 && speed != elev_ctrl.max_speed) {
                    elev_ctrl.setMaxSpeed((uint8_t) speed);
                }
                startManual(elev_ctrl, (uint8_t) el_dir, el_manual_owner);
            }
            return RIG_OK;
        }

        int reset(int) override {
            if (!config.allow_control) {
                return RIG_EACCESS;
            }
            return stop();
        }

        unsigned getStatus() override {
            unsigned status = 0;
            if (rotor_ctrl.is_rotating) {
                status |= ROT_STATUS_MOVING | ROT_STATUS_MOVING_AZ |
                          (rotor_ctrl.direction ? ROT_STATUS_MOVING_RIGHT : ROT_STATUS_MOVING_LEFT);
            }
            if (hasElevation() && elev_ctrl.is_rotating) {
                status |= ROT_STATUS_MOVING | ROT_STATUS_MOVING_EL |
                          (elev_ctrl.direction ? ROT_STATUS_MOVING_UP : ROT_STATUS_MOVING_DOWN);
            }
            return status;
        }

        std::string getInfo() override {
            std::string info = "RotorControl ESP32 v";
            info += version.c_str();
            return info;
        }

        float minAz() override { return Rotctld::minAz(); }
        float maxAz() override { return Rotctld::maxAz(); }
        bool hasElevation() override { return Rotctld::hasElevation(); }
        float minEl() override { return Rotctld::minEl(); }
        float maxEl() override { return Rotctld::maxEl(); }
        int model() override { return ROTCTLD_ROT_MODEL; }
    };

    RotorBackend backend;

    // ******
    // Server
    // ******

    // => Close a client, stop a manual rotation it started
    void closeClient(int i) {
        Client &c = clients[i];
        if (!c.active) {
            return;
        }
        c.socket.stop();
        c.buffer.clear();
        c.active = false;
        if (manual_owner == i) {
            manual_owner = -1;
            if (rotor_ctrl.is_rotating && !rotor_ctrl.is_auto_rotating) {
                Serial.println("[rotctld] Client disconnected during manual rotation, stopping rotor.");
                rotor_ctrl.stop();
            }
        }
        if (el_manual_owner == i) {
            el_manual_owner = -1;
            if (elev_ctrl.is_rotating && !elev_ctrl.is_auto_rotating) {
                Serial.println("[rotctld] Client disconnected during manual rotation, stopping elevation rotor.");
                elev_ctrl.stop();
            }
        }
        Serial.print("[rotctld] Client ");
        Serial.print(i);
        Serial.println(" disconnected.");
    }

    // => Start listening
    void startServer() {
        if (!config.enabled || !in_station_mode || listening) {
            return;
        }
        server.begin(config.port);
        server.setNoDelay(true);
        listening = true;
        Serial.print("[rotctld] Listening on port ");
        Serial.println(config.port);
    }

    // => Stop listening and close all clients
    void stopServer() {
        for (int i = 0; i < ROTCTLD_MAX_CLIENTS; ++i) {
            closeClient(i);
        }
        if (listening) {
            server.end();
            listening = false;
            Serial.println("[rotctld] Stopped.");
        }
    }

    // => Start the server if enabled, call once WiFi is connected
    void begin() {
        started = true;
        startServer();
    }

    // => Accept a new client. If all slots are in use, the client idle the longest is dropped.
    void acceptClients() {
        WiFiClient incoming = server.accept();
        if (!incoming) {
            return;
        }
        int slot = -1;
        for (int i = 0; i < ROTCTLD_MAX_CLIENTS; ++i) {
            if (!clients[i].active) {
                slot = i;
                break;
            }
        }
        if (slot < 0) {
            slot = 0;
            for (int i = 1; i < ROTCTLD_MAX_CLIENTS; ++i) {
                if (millis() - clients[i].last_ms > millis() - clients[slot].last_ms) {
                    slot = i;
                }
            }
            Serial.println("[rotctld] Too many clients, dropping the one idle the longest.");
            closeClient(slot);
        }
        Client &c = clients[slot];
        c.socket = incoming;
        c.socket.setNoDelay(true);
        c.buffer.clear();
        c.last_ms = millis();
        c.active = true;
        Serial.print("[rotctld] Client ");
        Serial.print(slot);
        Serial.print(" connected from ");
        Serial.println(c.socket.remoteIP());
    }

    // => Read data of a client and execute complete lines
    void handleClient(int i) {
        Client &c = clients[i];
        if (!c.socket.connected()) {
            closeClient(i);
            return;
        }

        char buf[64];
        int avail;
        while ((avail = c.socket.available()) > 0) {
            int n = c.socket.read((uint8_t *) buf, min(avail, (int) sizeof(buf)));
            if (n <= 0) {
                break;
            }
            c.last_ms = millis();
            for (int k = 0; k < n; ++k) {
                const char ch = buf[k];
                if (ch != '\n' && ch != '\r') {
                    if (c.buffer.size() < ROTCTLD_MAX_LINE_LENGTH) {
                        c.buffer += ch;
                    }
                    continue;
                }
                if (c.buffer.empty()) {
                    continue;
                }
                if (verbose) {
                    Serial.print("[rotctld] Client ");
                    Serial.print(i);
                    Serial.print(": ");
                    Serial.println(c.buffer.c_str());
                }
                std::string response;
                backend.client_index = i;
                const bool keep_open = processLine(c.buffer, backend, response);
                c.buffer.clear();
                if (!response.empty()) {
                    c.socket.write((const uint8_t *) response.data(), response.size());
                }
                if (!keep_open) {
                    closeClient(i);
                    return;
                }
            }
        }
    }

    // => Accept clients and handle their commands, call from main loop
    void loop() {
        if (!started) {
            return;
        }

        // Config changed via web UI
        if (restart_pending) {
            restart_pending = false;
            stopServer();
            startServer();
            sendSettings();
        }

        if (!listening) {
            return;
        }

        acceptClients();
        for (int i = 0; i < ROTCTLD_MAX_CLIENTS; ++i) {
            if (clients[i].active) {
                handleClient(i);
            }
        }

        // Manual rotation was stopped by someone else
        if (manual_owner >= 0 && !rotor_ctrl.is_rotating) {
            manual_owner = -1;
        }
        if (el_manual_owner >= 0 && !elev_ctrl.is_rotating) {
            el_manual_owner = -1;
        }

        // Client count changed -> tell web clients
        const uint8_t count = clientCount();
        if (count != client_count_prev) {
            client_count_prev = count;
            sendSettings();
        }
    }
}
