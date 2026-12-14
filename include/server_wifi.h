#ifndef SERVER_WIFI_h
#define SERVER_WIFI_h

// WLAN connection (access point / station mode) and ElegantOTA callbacks.
// Part of the web server, included by server.h

unsigned long ota_progress_millis = 0;

bool wifiLastConnected = false;

// ##############################################################################
//
//    ##      ## #### ######## ####
//    ##  ##  ##  ##  ##        ##
//    ##  ##  ##  ##  ##        ##
//    ##  ##  ##  ##  ######    ##
//    ##  ##  ##  ##  ##        ##
//    ##  ##  ##  ##  ##        ##
//     ###  ###  #### ##       ####
//
// ##############################################################################

// int wps_connect() {
//   Serial.println(F("WPS Anmeldung..."));
//   Serial.println(F("bitte warten"));
//   drawMsg("WPS Anmeldung...", "bitte warten", DB_INFO_OK);
//   delay(1000);
//   return false;
// }

void wifi_connect_ap() {
  requestSema.fullRedraw = true;
  BtnMenuStatus = BLMENU_CONNECTING; // Flag für MCU-Bootloader setzen
  WiFi.mode(WIFI_AP);
  WiFi.disconnect();           // sauberer Start, falls schon verbunden oder ein Verbindungsversuch läuft
  delay(250);
  WiFi.softAP("HX3 Mainboard", ""); // access point, kein PW
  Serial.println(F("SV: Access Point IP: 192.168.4.1"));
  drawCenterMsg("Access Point IP:", "192.168.4.1", DB_INFO_OK);
  delay(3000);
}

void wifi_connect_sta(bool do_scan = false) {
  requestSema.fullRedraw = true;
  BtnMenuStatus = BLMENU_CONNECTING; // Flag für MCU-Bootloader setzen
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(false); // Core verbindet bei Verbindungsverlust selbstständig und still neu wenn true
  delay(250);

  // Bei Mesh/Repeater mit gleicher SSID den Zugangspunkt mit dem stärksten Signal (RSSI) suchen
  // und gezielt per BSSID/Kanal verbinden, sonst wählt der ESP32 u.U. den schwächeren Router.
  // Die BSSID bleibt in der WiFi-Konfiguration, die automatische Wiederverbindung nutzt sie ebenfalls.
  uint8_t bestBssid[6];
  int32_t bestChannel = 0;
  int32_t bestRssi = -90;
  int attempts = 0;
  bool found = false;
  if (do_scan) {
    Serial.print(F("SV: Scanning WLAN for "));
    Serial.println(settings.ssid);
    drawCenterMsg("Scanning for ", settings.ssid, DB_INFO_OK);
    int n = WiFi.scanNetworks(false, true); // blockierend, ohne versteckte SSIDs
    for (int k = 0; k < n; k++) {
      if (WiFi.RSSI(k)> -90 ) {
        Serial.printf("SV: Found WLAN %s with RSSI %d dBm\r\n", WiFi.SSID(k).c_str(), WiFi.RSSI(k));
      }
      if (WiFi.SSID(k) == settings.ssid && WiFi.RSSI(k) > bestRssi) {
        bestRssi = WiFi.RSSI(k);
        bestChannel = WiFi.channel(k);
        memcpy(bestBssid, WiFi.BSSID(k), 6);
        found = true;
      }
    }
    WiFi.scanDelete();
    if (found) {
      Serial.printf("SV: Strongest AP %02X:%02X:%02X:%02X:%02X:%02X, ch %d, %d dBm)\r\n",
                    bestBssid[0], bestBssid[1], bestBssid[2], bestBssid[3], bestBssid[4], bestBssid[5],
                    (int)bestChannel, (int)bestRssi);
    }
  }

  drawCenterMsg("Connecting to", settings.ssid, DB_INFO);
  uint32_t connectTimeoutMs = 5000;
  do {
    // Mehrere Versuche, um eine Verbindung herzustellen
    Serial.print(F("SV: Connecting to "));
    Serial.print(settings.ssid);
    if (attempts > 0) {
      drawCenterMsg("Retry Connect", settings.ssid, DB_ERROR);
      Serial.print(F(", retry #"));
      Serial.print(attempts);
    }
    WiFi.disconnect();           // sauberer Start, falls schon verbunden oder ein Verbindungsversuch läuft
    if (found) {
      // WiFi.setScanMethod(WIFI_FAST_SCAN);
      WiFi.begin(settings.ssid, settings.password, bestChannel, bestBssid);
    } else {
      // Ohne Scan alle Kanäle durchsuchen und den stärksten Zugangspunkt wählen, nicht den erstbesten
      WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
      WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
      WiFi.begin(settings.ssid, settings.password);
    }
    uint32_t startMs = millis();
    while ((WiFi.status() != WL_CONNECTED)  && (millis() - startMs < connectTimeoutMs)) {
      Serial.write('.');
      delay(350);
    }
    Serial.println();
    attempts++;
    delay(1000);
    wifiLastConnected = (WiFi.status() == WL_CONNECTED) && (WiFi.localIP() != IPAddress(0,0,0,0));
    connectTimeoutMs = 8000; // längere Wartezeit für die nächsten Versuche
  } while (!wifiLastConnected && (attempts < 3));
    
  if (wifiLastConnected) {
    configTzTime(MY_TIMEZONE, MY_NTP_SERVER); // SNTP starten, hält die Systemuhr im Hintergrund aktuell
    drawCenterMsg("Browser Config IP: ", WiFi.localIP().toString().c_str(), DB_INFO);
    delay(MSG_DISPLAY_TIME);
    Serial.print("SV: WiFi OK, RSSI: ");
    Serial.print(WiFi.RSSI());
    Serial.print(" dBm) IP: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println(F("SV: WLAN Error - not connected!"));
    drawCenterMsg("WLAN Error", "Not connected!", DB_ERROR);
    delay(MSG_DISPLAY_TIME);
    WiFi.disconnect(true);
  }
}

// ##############################################################################
//
//     #######  ########    ###
//    ##     ##    ##      ## ##
//    ##     ##    ##     ##   ##
//    ##     ##    ##    ##     ##
//    ##     ##    ##    #########
//    ##     ##    ##    ##     ##
//     #######     ##    ##     ##
//
// ##############################################################################

#ifdef USE_OTA
void onOTAStart() {
  // Log when OTA has started
  Serial.println(F("SV: OTA update started!"));
  // <Add your own code here>
}

void onOTAProgress(size_t current, size_t final) {
  // Log every 1 second
  if (millis() - ota_progress_millis > 1000) {
    ota_progress_millis = millis();
    Serial.printf("SV: OTA Progress Current: %u bytes, Final: %u bytes\n", current, final);
  }
}

void onOTAEnd(bool success) {
  // Log when OTA has finished
  if (success) {
    Serial.println(F("SV: OTA update finished successfully"));
  } else {
    Serial.println(F("SV: Error during OTA update!"));
  }
  // <Add your own code here>
}
#endif // USE_OTA

#endif
