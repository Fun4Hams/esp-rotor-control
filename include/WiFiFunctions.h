#ifndef WIFIFUNCTIONS_H
#define WIFIFUNCTIONS_H

#include<Arduino.h>
#include<ESPAsyncWebServer.h>
#include<DNSServer.h>


namespace WiFiFunctions {

    const char PROGMEM networkItem[] =
      "<li><form class=\"network-form\" action=\"/network\" onsubmit=\"setDotsById('nw-btn-%d')\">"
      "<span class=\"l-align wrd-break\">%s</span>"
      "<span class=\"r-align small\">RSSI: %d</span>"
      "<input type=\"password\" placeholder=\"Passwort eingeben\" name=\"pw\" required>"
      "<button id=\"nw-btn-%d\" type=\"submit\" class=\"small\">Verbinden</button>"
      "<input type=\"hidden\" name=\"ssid\" value=\"%s\">"
      "<input type=\"hidden\" name=\"bssid\" value=\"%s\">"
      "</form></li>";

    // =============
    // Configuration
    // =============

    // WiFi credentials
    struct WiFiConfig {
        String ssid;
        String bssid;
        String password;
        uint8_t bssid_uint8t[6];
    };

    extern struct WiFiConfig wifi_config;

    // Loss of the WiFi connection since boot
    struct ConnectionInfo {
        uint16_t drops = 0;             // Number of lost connections
        uint8_t drop_reason = 0;        // Reason of the last loss reported by the driver, 0: none
        unsigned long drop_ms = 0;      // millis() of the last loss
        unsigned long outage_ms = 0;    // Duration of the last completed outage
    };

    extern struct ConnectionInfo connection;

    // => Clear WiFi credentials with empty strings
    bool resetCredentials();

    // =========
    // Utilities
    // =========

    // => Return ip url from current AP IP
    String get_ip_url();

    // =============
    // Networks Scan
    // =============

    // => Start async scan for WiFi-networks
    void startNetworkScan();
    // => Check for completion of async network scan and create <ul> of found networks
    void watchNetworkScan();

    // ======
    // Server
    // ======

    // => Initialise WiFi connection from saved parameters.
    // @return true if success, false if connecting fails
    bool initWiFi();

    // => Scan for the configured SSID and connect to the strongest AP
    void connectStrongest();

    // => Watch the connection and reconnect if it was lost. Never blocks, call from main loop.
    // @return time since the connection was lost in ms, 0 if connected
    unsigned long watchConnection();

    // => Start AP mode server and ask for local WiFi credentials.
    // @return true if success, false if server could no be started
    bool startAPServer(AsyncWebServer *server, DNSServer &dns_server);
}

#endif // WIFIFUNCTIONS_H
