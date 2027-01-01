#include <Arduino.h>
#include <ESPAsyncWebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <WiFi.h>
#include <Preferences.h>
#include <LittleFS.h>

#include <globals.h>
#include <WiFiFunctions.h>
#include <BlinkingLED.h>
#include <Timer.h>
#include <RotorServer.h>
#include <Settings.h>
#include <Users.h>
#include <Diagnostics.h>

#include <AppAssets.h>

extern BlinkingLED wifi_led;

namespace WiFiFunctions {

  // =============
  // Configuration
  // =============

  // PREFS instances
  Preferences wifi_prefs;

  // WiFi credentials
  struct WiFiConfig wifi_config;

    // => Convert wifi_bssid BSSID-String to uint8_t
  bool bssidToUint8() {
    int n_fields = sscanf(wifi_config.bssid.c_str(), "%hhX:%hhX:%hhX:%hhX:%hhX:%hhX",
                          &wifi_config.bssid_uint8t[0], &wifi_config.bssid_uint8t[1],
                          &wifi_config.bssid_uint8t[2], &wifi_config.bssid_uint8t[3],
                          &wifi_config.bssid_uint8t[4], &wifi_config.bssid_uint8t[5]);
    if (n_fields == 6 ) {
      return true;
    } else {
      return false;
    }
  }

  // => Save credentials to PREFS
  bool saveCredentials() {
    if (!wifi_prefs.begin("wifiPrefs", false)) {
      Serial.println("[WiFi] Error: Could not save WiFi credentials!");
      return false;
    }
    wifi_prefs.putString("ssid", wifi_config.ssid);
    wifi_prefs.putString("bssid", wifi_config.bssid);
    wifi_prefs.putString("pw", wifi_config.password);
    wifi_prefs.end();
    return true;
  }

  // => Load WiFi credentials from PREFS
  void loadCredentials() {
    if (!wifi_prefs.begin("wifiPrefs", true) && verbose) {
      Serial.println("[WiFi] Could not load WiFi credentials!");
      return;
    }
    wifi_config.ssid = wifi_prefs.getString("ssid", "");
    wifi_config.bssid = wifi_prefs.getString("bssid", "");
    wifi_config.password = wifi_prefs.getString("pw", "");
    wifi_prefs.end();
  }

  // => Clear WiFi credentials with empty strings
  bool resetCredentials() {
    if (!wifi_prefs.begin("wifiPrefs", false)) {
      Serial.println("[WiFi] Error: Could not reset WiFi credentials.");
      return false;
    }
    wifi_prefs.clear();
    wifi_prefs.end();
    return true;
  }


  // =========
  // Utilities
  // =========

  // => React to button interrupt for resetting WiFi credentials
  void resetCredentialsInterrupt() {
    Serial.print("[BTN] pressed. Waiting 2s to confirm...");
    delay(2000);
    if (!digitalRead(multi_button_pin)) {
      wifi_led.blinkBlocking(4, 250);
      Serial.println("[BTN] pressed. Resetting WiFi credentials and restart.");
      resetCredentials();
      Diagnostics::restart(Diagnostics::CAUSE_WIFI_SETUP);
    } else {
      multi_btn_pressed = false;
      Serial.println("failed.");
    }
  }

  // => Return ip url from current AP IP
  String get_ip_url() {
    return "http://" + WiFi.softAPIP().toString();
  }

  // => Init mDNS
  bool initMDNS() {
    if(!MDNS.begin(Settings::hostname.c_str())) {
        Serial.println("[WiFi] Error: Could not start mDNS");
        return false;
    }
    Serial.print("[Server] Local URL: http://");
    Serial.print(Settings::hostname);
    Serial.println(".local");
    return true;
  }


  // =============
  // Networks Scan
  // =============

  // AP mode buffers for alert messages and networks list
  String networks_html = "";
  String alert = "";


  // => Create HTML <li> item for a scanned network
  String networkItemHTML(int id, const String &ssid, const String &bssid, const int &rssi) {
    int buffer_size = sizeof(networkItem) - 12 + ssid.length() * 2 + bssid.length() + 10 + 48;
    char buffer[buffer_size];
    int written = snprintf(buffer, buffer_size, networkItem, id, ssid.c_str(), rssi, id, ssid.c_str(), bssid.c_str());

    if (written < buffer_size) {
      return buffer;
    } else {
      return "<li>Unidentifiziertes Netzwerk</li>";
    }
  }

  // => Start async scan for WiFi-networks
  void startNetworkScan() {
    Serial.println("[WiFi] Start async WiFi networks scan.");
    WiFi.scanNetworks(true);
  }

  // => Check for completion of async network scan and create <ul> of found networks
  // To be called from main loop
  void watchNetworkScan() {
    // Get scan state/result
    int16_t n = WiFi.scanComplete();

    // Scan in progress or not triggered
    if (n < 0) return;

    // No networks found
    if  (n == 0 ) {
      networks_html = "<p>Keine verfügbaren Netzwerke gefunden.<br>Bitte warte etwas und lade dann diese Seite erneut.</p>";
      return;
    }

    // At least one network found
    if (n > 0) {
      // Show found networks on serial monitor
      if (verbose) {
        Serial.println("--------------------------------------");
        for (int i = 0; i < n; ++i) {
          Serial.print(i + 1);
          Serial.print(": ");
          Serial.print(WiFi.SSID(i));
          Serial.print(" | ");
          Serial.print(WiFi.BSSIDstr(i));
          Serial.print(" (");
          Serial.print(WiFi.RSSI(i));
          Serial.println(")");
        }
        Serial.println("");
      }

      // Create network HTML-list
      networks_html = "<ul class=\"blocks\">";
      for (int i = 0; i < n; ++i) {
        networks_html += networkItemHTML(i, WiFi.SSID(i), WiFi.BSSIDstr(i), WiFi.RSSI(i));
      }
      networks_html += "</ul>";
      WiFi.scanDelete();
    }
  }



  // =======================================
  // Connect to the strongest access point
  // =======================================

  // Last disconnect reason reported by the WiFi driver, 0 = none
  volatile uint8_t last_disconnect_reason = 0;
  bool disconnect_logger_registered = false;

  struct ConnectionInfo connection;
  volatile bool is_up = false;            // Connection is established
  volatile bool attempt_failed = false;   // Driver gave up the running connect attempt

  // => Log the reason of every STA disconnect, helps diagnosing failed connects
  void registerDisconnectLogger() {
    if (disconnect_logger_registered) return;
    WiFi.onEvent([](WiFiEvent_t event, WiFiEventInfo_t info) {
      const uint8_t reason = info.wifi_sta_disconnected.reason;
      last_disconnect_reason = reason;
      if (is_up) {
        // Keep the reason of the loss itself, failed reconnects report their own
        is_up = false;
        connection.drop_reason = reason;
      } else if (reason != WIFI_REASON_ASSOC_LEAVE) {
        // ASSOC_LEAVE is the result of our own WiFi.disconnect()
        attempt_failed = true;
      }
      Serial.printf("[WiFi] Disconnected, reason %u (%s)\n",
                    info.wifi_sta_disconnected.reason,
                    WiFi.disconnectReasonName((wifi_err_reason_t) info.wifi_sta_disconnected.reason));
    }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
    disconnect_logger_registered = true;
  }

  // => Connect to the access point with the strongest signal (locked to its BSSID
  // and channel) out of n scan results. Falls back to a plain SSID connect, if the
  // scan did not find the network (e.g. hidden SSID).
  void connectFromScan(const int16_t n) {
    int best = -1;
    if (n > 0) {
      for (int i = 0; i < n; ++i) {
        if (WiFi.SSID(i) != wifi_config.ssid) continue;
        if (verbose) {
          Serial.printf("[WiFi] Found AP %s {%s} ch %d, RSSI %d\n",
                        WiFi.SSID(i).c_str(), WiFi.BSSIDstr(i).c_str(),
                        WiFi.channel(i), WiFi.RSSI(i));
        }
        if (best < 0 || WiFi.RSSI(i) > WiFi.RSSI(best)) best = i;
      }
    } else if (n < 0) {
      Serial.printf("[WiFi] Network scan failed (%d).\n", n);
    }

    attempt_failed = false;
    if (best >= 0) {
      uint8_t bssid[6];
      memcpy(bssid, WiFi.BSSID(best), 6);
      int32_t channel = WiFi.channel(best);
      Serial.printf("[WiFi] Connecting to strongest AP %s {%s} ch %d, RSSI %d\n",
                    wifi_config.ssid.c_str(), WiFi.BSSIDstr(best).c_str(),
                    channel, WiFi.RSSI(best));
      WiFi.scanDelete();
      WiFi.begin(wifi_config.ssid.c_str(), wifi_config.password.c_str(), channel, bssid);
      return;
    }
    WiFi.scanDelete();

    // Network not seen in scan: let the driver search all channels itself
    // and pick the strongest AP with this SSID.
    WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
    WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
    Serial.print("[WiFi] SSID not found in scan. Connecting to ");
    Serial.print(wifi_config.ssid);
    Serial.println(" by SSID only (all-channel scan, strongest signal).");
    WiFi.begin(wifi_config.ssid.c_str(), wifi_config.password.c_str());
  }

  // => Scan and connect to the strongest access point.
  // Blocks for the duration of the scan (about 2-4 s), only used during setup.
  void connectStrongest() {
    // Make sure no connect attempt is running, a scan would otherwise fail
    WiFi.disconnect(false, false);
    delay(100);

    // Synchronous scan, all channels, include hidden networks
    connectFromScan(WiFi.scanNetworks(false, true));
  }


  // ============================
  // Reconnect after a lost connection
  // ============================
  // Only one attempt runs at a time and it is never interrupted before it failed
  // or timed out. The Arduino core's own auto reconnect is off, it would interfere.

  const unsigned long retry_delay_ms = 1000;      // Pause before a scan
  const unsigned long attempt_timeout_ms = 15000; // Incl. getting an IP address
  const unsigned long scan_timeout_ms = 12000;
  const int8_t weak_rssi = -70;                   // Look for a better AP below this signal

  enum ConnectionPhase {
    PHASE_CONNECTED,
    PHASE_LOST,           // Just lost, wait for the driver to settle
    PHASE_PAUSE,          // Disconnected, wait before scanning
    PHASE_SCANNING,
    PHASE_CONNECTING
  };
  ConnectionPhase phase = PHASE_CONNECTED;
  unsigned long phase_ms = 0;
  int8_t last_rssi = 0;               // Signal while still connected
  Timer rssi_timer(5000);

  void setPhase(const ConnectionPhase new_phase) {
    phase = new_phase;
    phase_ms = millis();
  }

  // => Abort what is running and scan after a pause
  void pauseBeforeScan() {
    WiFi.disconnect(false, false);
    setPhase(PHASE_PAUSE);
  }

  // => Watch the connection and reconnect if it was lost. Never blocks, call from main loop.
  // @return time since the connection was lost in ms, 0 if connected
  unsigned long watchConnection() {
    if (WiFi.isConnected()) {
      if (phase != PHASE_CONNECTED) {
        connection.outage_ms = millis() - connection.drop_ms;
        is_up = true;
        setPhase(PHASE_CONNECTED);
        Serial.printf("[WiFi] Reconnected after %lu ms.\n", connection.outage_ms);
        last_rssi = WiFi.RSSI();
      } else if (rssi_timer.passed()) {
        last_rssi = WiFi.RSSI();
      }
      return 0;
    }

    const unsigned long elapsed = millis() - phase_ms;
    switch (phase) {
      case PHASE_CONNECTED:
        if (is_up) {
          // No disconnect event, e.g. IP address lost
          is_up = false;
          connection.drop_reason = 0;
        }
        connection.drop_ms = millis();
        ++connection.drops;
        Serial.println("[WiFi] Connection lost! Reconnecting...");
        setPhase(PHASE_LOST);
        break;

      case PHASE_LOST:
        if (elapsed < 500) break;
        if (last_rssi < weak_rssi) {
          pauseBeforeScan();
          break;
        }
        // Fastest way back: same access point, without a scan
        WiFi.disconnect(false, false);
        attempt_failed = false;
        WiFi.begin();
        setPhase(PHASE_CONNECTING);
        break;

      case PHASE_PAUSE:
        if (elapsed < retry_delay_ms) break;
        WiFi.scanNetworks(true, true);
        setPhase(PHASE_SCANNING);
        break;

      case PHASE_SCANNING: {
        const int16_t n = WiFi.scanComplete();
        if (n == WIFI_SCAN_RUNNING && elapsed < scan_timeout_ms) break;
        connectFromScan(n);
        setPhase(PHASE_CONNECTING);
        break;
      }

      case PHASE_CONNECTING:
        if (attempt_failed || elapsed >= attempt_timeout_ms) {
          Serial.printf("[WiFi] Reconnect failed, last reason: %u (%s)\n", last_disconnect_reason,
                        WiFi.disconnectReasonName((wifi_err_reason_t) last_disconnect_reason));
          pauseBeforeScan();
        }
        break;
    }
    return max(millis() - connection.drop_ms, 1ul);
  }

  // =================================================
  // Initialise WiFi connection from saved parameters.
  // =================================================

  // => Initialise WiFi connection from saved parameters.
  // @return true if success, false if connecting fails
  bool initWiFi() {
    // Load WiFi credentials from Prefs
    loadCredentials();
    Serial.print("[WiFi] from PREFS: (SSID) ");
    Serial.print(wifi_config.ssid);
    Serial.print(" {");
    Serial.print(wifi_config.bssid);
    Serial.print("} | (PW) ");
    Serial.println(wifi_config.password);

    // Check for SSID
    if (wifi_config.ssid == "") {
      Serial.println("[WiFi] Can not connect WiFi. SSID is missing.");
      return false;
    }

    // The saved BSSID is only informational: the AP is chosen by a scan
    // before every connect attempt (strongest signal wins).

    // Set hostname for DHCP/DNS. Must be set before WiFi.mode(), the
    // Arduino core applies it to the network interface when STA starts.
    WiFi.setHostname(Settings::hostname.c_str());

    // Set WiFi mode
    if (!WiFi.mode(WIFI_STA)) {
      Serial.println("[WiFi] Error: Could not set WiFi to STATION mode.");
      return false;
    }


    // Try repeatedly to connect to WiFi for 6 seconds
    // Reset when button pressed for two seconds
    uint8_t n_try = 1;
    Timer connect_timer(6000);  // 6 s

    // Don't keep credentials in the driver's own flash storage and
    // don't let the Arduino core retry on its own, we handle retries here
    WiFi.persistent(false);
    WiFi.setAutoReconnect(false);
    WiFi.setSleep(false);
    registerDisconnectLogger();

    // Connect WiFi, first try
    connectStrongest();
    connect_timer.start();

    // Try continuously to connect WiFi
    while (!WiFi.isConnected()) {
      // Check for interrupt
      if (multi_btn_pressed) {
        resetCredentialsInterrupt();
      }

      // Retry after interval, with a fresh scan for the strongest AP
      if (connect_timer.passed()) {
        Serial.print("[Try ");
        Serial.printf("%2d", n_try);
        Serial.print("] Failed to connect. WiFi-Status: ");
        Serial.print(WiFi.status());
        Serial.print(", last reason: ");
        Serial.print(last_disconnect_reason);
        Serial.print(" (");
        Serial.print(WiFi.disconnectReasonName((wifi_err_reason_t) last_disconnect_reason));
        Serial.println(")");
        wifi_led.blinkBlocking(1, 250);
        connectStrongest();
        connect_timer.start();
        n_try++;
      }

      // Reboot after 99 tries
      if (n_try >= 99) {
        Serial.println("[WiFi] Failed to connect 99 times. Rebooting device.");
        delay(1000);
        Diagnostics::restart(Diagnostics::CAUSE_WIFI_LOST);
      }
    }

    // Enable IPv6
    /*
    if(WiFi.enableIpV6()) {
      Serial.print("[WiFi] Enabled IPv6.");
    }
    */

    // Connection established
    Serial.print("[Try ");
    Serial.printf("%2d", n_try);
    Serial.print("] Connection established. IP: ");
    Serial.println(WiFi.localIP());

    // From now on watchConnection() handles a loss of the connection
    last_rssi = WiFi.RSSI();
    is_up = true;

    initMDNS();
    return true;
  }


  // ===============
  // Start AP server
  // ===============

  // => HTML template processor
  String processor(const String &var) {
    if (var == "ALERT") {
      return alert;
    }
    if (var == "USER") {
      return Users::firstAdmin();
    }
    if (var == "PASSWORD") {
      // Passwords are stored hashed, leave empty to keep the current one
      return String();
    }
    if (var == "PORT") {
      return String(rotor_server.config.port);
    }
    if (var == "NETWORKS") {
      return networks_html;
    }
    return String();
  }

  // => Start AP mode server and ask for local WiFi credentials.
  // @return true if success, false if server could no be started
  bool startAPServer(AsyncWebServer *server, DNSServer &dns_server) {
    in_station_mode = false;  // not connected to a WiFi network

    // Define server with standard HTTP port 80
    server = new AsyncWebServer(80);

    // Start WiFi in AP mode
    if (!WiFi.mode(WIFI_AP)) {
      Serial.println("[WiFi] Error: Could not set WiFi to AP mode!");
      return false;
    }

    // Set custom IP address
    if (use_custom_ip) {
      IPAddress local_ip(ip[0], ip[1], ip[2], ip[3]);
      IPAddress gateway(ip[0], ip[1], ip[2], ip[3]);
      IPAddress subnet(255, 255, 255, 0);
      if (!WiFi.softAPConfig(local_ip, gateway, subnet)){
        Serial.println("[WiFi] Error: Could not set AP configuration!");
        return false;
      }
    }

    // Enable mDNS
    initMDNS();
    
    // Start WiFI AP
    char ap_ssid[63];
    snprintf(ap_ssid, sizeof(ap_ssid), "%s-%s", ap_ssid_name, esp_id.c_str());
    if (!WiFi.softAP(ap_ssid, NULL)) {
      Serial.println("[WiFi] Error: Could not start AP!");
      return false;
    }
    Serial.print("[WiFi] Started access point at: (IP) ");
    Serial.print(WiFi.softAPIP());
    Serial.print(" | (URL) ");
    Serial.print(get_ip_url());
    Serial.print(":");
    Serial.println(80);

    // Start DNS Server for captive portal
    // Redirects all URLs to AP server
    dns_server.setTTL(300);
    dns_server.setErrorReplyCode(DNSReplyCode::NoError);
    if (dns_server.start(53, "*", WiFi.softAPIP())) {
      Serial.println("[DNS] Started DNS server for captive portal.");
    } else {
      Serial.println("[DNS] Error: Could not start DNS server for captive portal.");
    }

    // Load rotor server config
    rotor_server.loadConfig();
    rotor_server.printConfig();
    Users::init();

    // --------------------------
    // Configure AP server routes
    // --------------------------

    // Root URL
    // --------
    server->on("/", HTTP_GET, [](AsyncWebServerRequest* request) {
      alert = "";
      request->send(LittleFS, "/ap-index.html", String(), false, processor);
    });

    // Set WiFi credentials
    // --------------------
    server->on("/network", HTTP_GET, [](AsyncWebServerRequest* request) {
      bool success = false;
      if (request->hasParam("pw") && request->hasParam("ssid") && request->hasParam("bssid")) {
        // Unpack parameters, WiFi credentials
        wifi_config.ssid = request->getParam("ssid")->value();
        wifi_config.bssid = request->getParam("bssid")->value();
        wifi_config.password = request->getParam("pw")->value();

        Serial.print("Received WiFI credentials: (SSID) ");
        Serial.print(wifi_config.ssid);
        Serial.print(" (");
        Serial.print(wifi_config.bssid);
        Serial.print(") | (PW) ");
        Serial.println(wifi_config.password);

        success = saveCredentials();
      }

      if (success) {
        // Send message and reboot ESP
        char msg[200];
        snprintf(msg, sizeof(msg),
                 "Der Rotor Controller startet sich jetzt neu und versucht sich mit dem Netzwerk %s {%s} zu verbinden.",
                 wifi_config.ssid.c_str(), wifi_config.bssid.c_str());
        request->send(200, "text/plain", msg);
        delay(2000);
        Diagnostics::restart(Diagnostics::CAUSE_WIFI_SETUP);
      } else {
        // Could not receive/save credentials
        alert += "Fehler: Die Netzwerkauswahl konnte nicht übernommen werden!<br>";
        request->send(LittleFS, "/ap-index.html", String(), false, processor);
      }
    });


    // Set server config
    // -----------------
    server->on("/config", HTTP_GET, [](AsyncWebServerRequest* request) {
      bool success = false;

      if (request->hasParam("user") && request->hasParam("pw") && request->hasParam("port")) {
        // Unpack parameters, server config
        const String user = request->getParam("user")->value();
        const String pw = request->getParam("pw")->value();
        rotor_server.config.port = (uint16_t) request->getParam("port")->value().toInt();

        Serial.print("Received server config: (Admin) ");
        Serial.print(user);
        Serial.print(" | (Port) ");
        Serial.println(rotor_server.config.port);

        success = rotor_server.saveConfig();

        // Create the admin or set its password. Empty password keeps the current one.
        if (success && pw.length()) {
          String err = Users::setUser(user, pw, Users::ROLE_ADMIN);
          if (err.length()) {
            Serial.print("Could not save admin user: ");
            Serial.println(err);
            success = false;
          }
        }
      }

      // Could not receive/save server config
      if (success) {
        alert += "Neue Serverkonfiguration wurde übernommen.<br>";
      } else {
        alert += "Fehler: Die Serverkonfiguration konnte nicht übernommen werden!<br>";
      }
      request->send(LittleFS, "/ap-index.html", String(), false, processor);
    });


    // Reset server config
    // --------------------
    server->on("/reset", HTTP_GET, [](AsyncWebServerRequest* request) {
      // Reset server config
      // Also resets the users to the default admin, for when the admin password is lost
      bool success = rotor_server.resetConfig() && Users::resetToDefault();

      if (success) {
        Serial.print("Reset server config to: (Admin) ");
        Serial.print(sta_default_user);
        Serial.print(" | (Port) ");
        Serial.println(rotor_server.config.port);
        alert += "Die Serverkonfiguration wurde zurückgesetzt.<br>";
      } else {
        Serial.println("Received request to reset server config | Error: Could not reset server configuration.");
        alert += "Die Serverkonfiguration konnte nicht zurückgesetzt.<br>";
      }
      request->send(LittleFS, "/ap-index.html", String(), false, processor);
    });


    // Trigger a rescan for networks
    // -----------------------------
    server->on("/rescan", HTTP_ANY, [](AsyncWebServerRequest* request) {
      request->redirect("/");
      scan_now = true;
    });


    // Catch all route
    // ---------------
    server->onNotFound([](AsyncWebServerRequest *request){
      request->redirect(get_ip_url());
      Serial.println(request->url());
      Serial.println(request->host());
    });


    // Static files (CSS, fonts)
    // -------------------------
    /*server->serveStatic("/ap-styles.css", LittleFS, "/ap-styles.css");
    server->serveStatic("/inter-regular.woff2", LittleFS, "/inter-regular.woff2");
    server->serveStatic("/inter-700.woff2", LittleFS, "/inter-700.woff2");
    server->on("/favicon.ico",[](AsyncWebServerRequest *request){request->send(404);});
    */


    // Fonts
    // -----
    server->on("/inter-regular.woff2", HTTP_GET, [](AsyncWebServerRequest* request) {
      AsyncWebServerResponse *response = request->beginResponse_P(200, "font/woff2", inter_regular_woff2, inter_regular_woff2_len);
      response->addHeader("cache-control", ASSET_CACHE_CONTROL);
      request->send(response);
    });

    server->on("/inter-700.woff2", HTTP_GET, [](AsyncWebServerRequest* request) {
      AsyncWebServerResponse *response = request->beginResponse_P(200, "font/woff2", inter_700_woff2, inter_700_woff2_len);
      response->addHeader("cache-control", ASSET_CACHE_CONTROL);
      request->send(response);
    });

    // Favicons
    // --------
    server->on("/favicon-16x16.png", HTTP_GET, [](AsyncWebServerRequest* request) {
      AsyncWebServerResponse *response = request->beginResponse_P(200, "image/png", favicon_16x16_png, favicon_16x16_png_len);
      response->addHeader("cache-control", ASSET_CACHE_CONTROL);
      request->send(response);
    });

    server->on("/favicon-32x32.png", HTTP_GET, [](AsyncWebServerRequest* request) {
      AsyncWebServerResponse *response = request->beginResponse_P(200, "image/png", favicon_32x32_png, favicon_32x32_png_len);
      response->addHeader("cache-control", ASSET_CACHE_CONTROL);
      request->send(response);
    });

    server->on("/apple-touch-icon.png", HTTP_GET, [](AsyncWebServerRequest* request) {
      AsyncWebServerResponse *response = request->beginResponse_P(200, "image/png", apple_touch_icon_png, apple_touch_icon_png_len);
      response->addHeader("cache-control", ASSET_CACHE_CONTROL);
      request->send(response);
    });


    // Captive Portal responses
    // ------------------------
    server->on("/connecttest.txt",[](AsyncWebServerRequest *request){request->redirect("http://logout.net");}); // windows 11 captive portal workaround
    server->on("/wpad.dat",[](AsyncWebServerRequest *request){request->send(404);});                            // honestly don't understand what this is but a 404 stops win 10 keep calling this repeatedly and panicking the esp32
    //-----
    server->on("/generate_204",[](AsyncWebServerRequest *request){request->redirect(get_ip_url());});   // android captive portal redirect
    server->on("/redirect",[](AsyncWebServerRequest *request){request->redirect(get_ip_url());});       // microsoft redirect
    server->on("/canonical.html",[](AsyncWebServerRequest *request){request->redirect(get_ip_url());}); // firefox captive portal call home
    server->on("/success.txt",[](AsyncWebServerRequest *request){request->send(200);});                 // firefox captive portal call home
    server->on("/ncsi.txt",[](AsyncWebServerRequest *request){request->redirect(get_ip_url());});       // windows call home

    // Apple iOS workaround
    server->on("/hotspot-detect.html",[](AsyncWebServerRequest *request){
      char captive_template[] = 
        "<!DOCTYPE html>"
        "<html><head><meta http-equiv=\"refresh\" content=\"0;url=http://%s\" /></head>"
        "<body><div style=\"display:flex;justify-content:center;\">"
        "<a href=\"http://%s\" style=\"font-family:sans-serif;font-size:2em;padding:1em;text-align:center\">"
        "RotorControl Setup"
        "</a></div></body></html>";
      char captive_buffer[sizeof(captive_template) + 26]; // 26 = 2x length of IPv4 address - 2x lenght of "%s"
      snprintf(captive_buffer, sizeof(captive_buffer), captive_template, get_ip_url().c_str(), get_ip_url().c_str());
      AsyncWebServerResponse *response = request->beginResponse(200, "text/html", captive_buffer);
      request->send(response);
    });


    // Start server
    // ------------
    server->begin();
    Serial.println("[Server] started in AP mode.\n\r");

    // Start first network scan
    scan_now = true;

    return true;
  }
}
