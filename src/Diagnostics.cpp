#include <Arduino.h>
#include <ArduinoJson.h>
#include <WiFi.h>
#include <esp_system.h>

#include <globals.h>
#include <Diagnostics.h>
#include <RotorSocket.h>        // Exposes Global: websocket
#include <WiFiFunctions.h>

#define RESTART_INFO_MAGIC 0x524F5431

namespace Diagnostics {
    // Survives a software restart, but not a loss of power
    struct RestartInfo {
        uint32_t magic;
        uint8_t cause;
        uint8_t wifi_reason;
    };
    RTC_NOINIT_ATTR RestartInfo restart_info;

    const char* restart_reason = "unknown";
    uint8_t restart_wifi_reason = 0;    // Only set after a restart caused by WiFi

    // Longest time a single section of the main loop has taken
    unsigned long mark_ms = 0;
    unsigned long max_stall_ms = 0;
    const char* max_stall_section = "";

    // => Name of the cause saved before a software restart
    const char* causeName(const uint8_t cause) {
        switch (cause) {
            case CAUSE_USER:       return "user";
            case CAUSE_UPDATE:     return "update";
            case CAUSE_WIFI_LOST:  return "wifiLost";
            case CAUSE_WIFI_SETUP: return "wifiSetup";
            case CAUSE_ERROR:      return "error";
            default:               return "software";
        }
    }

    void init() {
        const bool has_info = restart_info.magic == RESTART_INFO_MAGIC;
        switch (esp_reset_reason()) {
            case ESP_RST_POWERON:  restart_reason = "powerOn"; break;
            case ESP_RST_BROWNOUT: restart_reason = "brownout"; break;
            case ESP_RST_PANIC:    restart_reason = "crash"; break;
            case ESP_RST_INT_WDT:
            case ESP_RST_TASK_WDT:
            case ESP_RST_WDT:      restart_reason = "watchdog"; break;
            case ESP_RST_SW:
                restart_reason = causeName(has_info ? restart_info.cause : CAUSE_NONE);
                if (has_info && restart_info.cause == CAUSE_WIFI_LOST) {
                    restart_wifi_reason = restart_info.wifi_reason;
                }
                break;
            default:               restart_reason = "unknown"; break;
        }
        restart_info = {RESTART_INFO_MAGIC, CAUSE_NONE, 0};

        Serial.print("[ESP] Restart reason: ");
        Serial.println(restart_reason);
    }

    void restart(const RestartCause cause) {
        restart_info = {RESTART_INFO_MAGIC, (uint8_t) cause, WiFiFunctions::connection.drop_reason};
        ESP.restart();
    }

    void mark(const char* section) {
        const unsigned long now = millis();
        // mark_ms is 0 before the first section
        if (mark_ms && now - mark_ms > max_stall_ms) {
            max_stall_ms = now - mark_ms;
            max_stall_section = section;
        }
        mark_ms = now;
    }

    // => Readable name of a WiFi disconnect reason, empty if there is none
    String reasonText(const uint8_t reason) {
        if (!reason) {
            return String();
        }
        return String(WiFi.disconnectReasonName((wifi_err_reason_t) reason)) + " (" + reason + ")";
    }

    void send() {
        // Local buffer: called from the main loop and from the webserver task
        String msg = MSG_ID_SETTINGS;
        msg += "|";

        const WiFiFunctions::ConnectionInfo &con = WiFiFunctions::connection;
        StaticJsonDocument<768> doc;
        doc["rssi"] = (String) WiFi.RSSI();
        doc["wifiBssid"] = WiFi.BSSIDstr();
        doc["wifiChannel"] = WiFi.channel();
        doc["wifiDrops"] = con.drops;
        doc["wifiDropReason"] = reasonText(con.drop_reason);
        doc["wifiDropMinutes"] = con.drops ? (int32_t) ((millis() - con.drop_ms) / 60000) : -1;
        doc["wifiOutageSeconds"] = (con.outage_ms + 500) / 1000;
        doc["restartReason"] = restart_reason;
        doc["restartWifiReason"] = reasonText(restart_wifi_reason);
        doc["maxStallMs"] = max_stall_ms;
        doc["maxStallSection"] = max_stall_section;
        doc["freeHeap"] = ESP.getFreeHeap();
        doc["minFreeHeap"] = ESP.getMinFreeHeap();

        serializeJson(doc, msg);
        websocket.textAll(msg);
    }
}
