#include <Arduino.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <atomic>
#include <mutex>

#include <globals.h>
#include <PositionLock.h>
#include <RotorController.h>    // Exposes Global: rotor_ctrl, elev_ctrl
#include <RotorSocket.h>        // Exposes Global: websocket

#define POSLOCK_PREFS_KEY "posLockPrefs"

namespace PositionLock {
    std::atomic<bool> locked{false};    // Read from the main loop, webserver and MQTT task
    std::atomic<bool> saved{true};      // Is the current state stored in PREFS?
    std::mutex set_mutex;

    // => Load state from PREFS
    void init() {
        Preferences prefs;
        if (prefs.begin(POSLOCK_PREFS_KEY, true)) {
            locked = prefs.getBool("locked", false);
            prefs.end();
        }
        if (locked) {
            Serial.println("[PositionLock] Rotor position is locked.");
        }
    }

    // => Is rotating blocked?
    bool isLocked() {
        return locked;
    }

    // => Save state to PREFS
    bool save(const bool lock) {
        Preferences prefs;
        if (!prefs.begin(POSLOCK_PREFS_KEY, false)) {
            return false;
        }
        const bool success = prefs.putBool("locked", lock) > 0;
        prefs.end();
        return success;
    }

    // => Lock / release and save, distribute to clients
    void set(const bool lock) {
        {
            std::lock_guard<std::mutex> guard(set_mutex);
            if (lock != locked || !saved) {
                // Block new rotations first, then stop the running ones
                locked = lock;
                if (lock) {
                    rotor_ctrl.stop();
                    elev_ctrl.stop();
                }
                saved = save(lock);
                Serial.println(lock ? "[PositionLock] Locked." : "[PositionLock] Released.");
                if (!saved) {
                    Serial.println("[PositionLock] Error: Could not save state to PREFS.");
                }
            }
        }
        send();
    }

    // => Handle a message from a web client
    void receive(const char* json) {
        StaticJsonDocument<64> doc;
        DeserializationError err = deserializeJson(doc, json);
        if (err) {
            Serial.print("[PositionLock] Error: JSON parse failed: ");
            Serial.println(err.f_str());
            return;
        }
        JsonVariant val = doc["locked"];
        if (val.is<bool>()) {
            set(val.as<bool>());
        }
    }

    // => Send state to web clients
    void send() {
        String msg = MSG_ID_POSLOCK;
        msg += "|";
        StaticJsonDocument<64> doc;
        doc["locked"] = isLocked();
        doc["saved"] = (bool) saved;
        serializeJson(doc, msg);
        websocket.textAll(msg);
    }
}
