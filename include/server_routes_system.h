#ifndef SERVER_ROUTES_SYSTEM_h
#define SERVER_ROUTES_SYSTEM_h

// Web server routes for system functions: index page, WLAN setup, uploads,
// bootloader commands, reset and the board info page.
// Part of the web server, included by server.h

// Während eines Uploads zur SPI-Flash des HX3 alle Datenanfragen abweisen (503). Nur Seiten und Dateien 
// (Pfad "/" oder mit Dateiendung) dürfen weiter geladen werden, sie benötigen weder SPI noch HX3.
void server_add_upload_guard() {
  static bool uploadGuardInstalled = false; // init_server() wird bei Reconnect erneut aufgerufen
  if (!uploadGuardInstalled) {
    uploadGuardInstalled = true;
    server.addMiddleware([](AsyncWebServerRequest *request, ArMiddlewareNext next) {
      // Jede Bedienung über den Browser beendet den Bildschirmschoner und startet dessen Timeout neu. Das zyklische
      // Polling der Panel-Seiten (cached=1) zählt nicht, sonst würde ein offener Browser-Tab ihn dauerhaft verhindern.
      if (!request->hasParam("cached")) {
        endScreensaver(); // setzt nur ein Flag, gezeichnet wird in loop()
        lastUserInputTime = millis();
      }
      if (dfUploadRunning) {
        const String &url = request->url();
        bool isFile = (url == "/") || (url.lastIndexOf('.') > url.lastIndexOf('/'));
        if (!isFile) {
          DPRINTF("SV: Request rejected, upload running: ");
          DPRINTLN(url);
          request->send(503, "text/plain", "UPLOAD IN PROGRESS");
          return;
        }
      }
      next();
    });
  }
}

void server_routes_system() {
  // Route for root / web page
  server.on("/saveinits", HTTP_GET, [](AsyncWebServerRequest *request) {
    DJSPRINTLNF("SV: Index Get Req");
    String value, param, redirect;
    redirect = "/";
    // Handler fuer einzelne Parameter

    // Basisdaten
    if (request->hasParam("ssid_sta")) {
      value = request->getParam("ssid_sta")->value();
      value.toCharArray(settings.ssid, value.length() + 1);
      DPRINTF("SV: Set SSID: ");
      DPRINTLN(settings.ssid);
    }

    if (request->hasParam("pass_sta")) {
      value = request->getParam("pass_sta")->value();
      value.toCharArray(settings.password, value.length() + 1);
  	  DPRINTF("SV: Set Password: ");
      DPRINTLN(settings.password);
    }

    if (request->hasParam("param_page")) {
      value = request->getParam("param_page")->value();
      currentParamPage = value.toInt();
      DPRINTF("SV: Set Param Page: ");
      DPRINTLN(currentParamPage);
    }

    if (request->hasParam("hascheckbox")) {
      DPRINTLNF("SV: Set Switches");
      if(request->hasParam("sta_mode")) // wird gesendet oder gar nicht
        settings.wifiMode = 1;
      else
        settings.wifiMode = 2; // AP mode
    }
    hx3EditArray[EDIT_IDX_WIFIMODE] = settings.wifiMode; // make editable item
    // alle Werte abspeichern
    saveCredentials();
    // Seite nochmal aktualisiert senden
    request->redirect(redirect); 
  });

  // run handleUpload function when any file is uploaded to SPIFFS
  server.on("/upload", HTTP_POST, [](AsyncWebServerRequest *request) {
      DPRINTLNF("SV: Index Upload done");
      request->redirect("/"); 
  }, handleUpload);

   // run handleUpload function when a DFU or BIN/DAT file is uploaded
  server.on("/upload_df", HTTP_POST, [](AsyncWebServerRequest *request) {
      if (dfUploadBlocked) {
        DPRINTLNF("SV: Upload rejected, bootloader active");
        request->redirect("/?df_bootloader=1");
        return;
      }
      if (!dfUploadLastFileValid) {
        DPRINTLNF("SV: Uploaded file invalid");
        request->redirect("/?df_fileerr=1");
      } else if (dfUploadErrFlags != ERR_DF_OK) {
        DPRINTF("SV: Errors during flash write, flags: 0x");
        DPRINTLN(dfUploadErrFlags, HEX);
        request->redirect("/?df_flasherr=1");
      } else {
        DPRINTLNF("SV: Upload OK");
        request->redirect("/");
      }
      requestSema.uploadEnded = true; // Flag setzen, um Upload-Ende zu signalisieren, wird in loop() abgefragt
  }, handleUpload_df);

  // Route for WLAN scan (SSID selection list)
  server.on("/scanwifi", HTTP_GET, [](AsyncWebServerRequest *request) {
    DPRINTLNF("SV: Scan WiFi Req");
    // Asynchroner WLAN-Scan: erster Aufruf startet den Scan, weitere Aufrufe liefern {"scanning":true}, danach die Liste.
    int16_t n = WiFi.scanComplete();
    if (n == WIFI_SCAN_RUNNING) {
      request->send(200, "application/json", "{\"scanning\":true}");
      return;
    }
    if (n < 0) {
      WiFi.scanNetworks(true, false); // async, keine versteckten SSIDs
      request->send(200, "application/json", "{\"scanning\":true}");
      return;
    }
    // Scan fertig: gleiche SSIDs (Mesh/Repeater) zusammenfassen, nur Signale > -70 dBm, stärkste zuerst
    const int maxEntries = 16;
    String ssids[maxEntries];
    int32_t rssis[maxEntries];
    int count = 0;
    for (int k = 0; k < n; k++) {
      String s = WiFi.SSID(k);
      int32_t r = WiFi.RSSI(k);
      if (s.length() == 0 || r <= -70) continue;
      int pos = -1;
      for (int j = 0; j < count; j++) if (ssids[j] == s) { pos = j; break; }
      if (pos >= 0) {
        if (r > rssis[pos]) rssis[pos] = r;
      } else if (count < maxEntries) {
        ssids[count] = s;
        rssis[count++] = r;
      }
    }
    WiFi.scanDelete(); // nächster Aufruf startet einen neuen Scan
    for (int a = 0; a < count - 1; a++) { // nach RSSI absteigend sortieren
      for (int b = a + 1; b < count; b++) {
        if (rssis[b] > rssis[a]) {
          int32_t tr = rssis[a]; rssis[a] = rssis[b]; rssis[b] = tr;
          String ts = ssids[a]; ssids[a] = ssids[b]; ssids[b] = ts;
        }
      }
    }
    String json = "{\"scanning\":false,\"networks\":[";
    for (int a = 0; a < count; a++) {
      String esc = ssids[a];
      esc.replace("\\", "\\\\");
      esc.replace("\"", "\\\"");
      if (a) json += ",";
      json += "{\"ssid\":\"" + esc + "\",\"rssi\":" + String(rssis[a]) + "}";
    }
    json += "]}";
    request->send(200, "application/json", json);
  });

   // Route for bootloader buttons (Start DFU, Failsafe FW/FPGA, SD Card Update, Exit Bootloader)
  server.on("/bootloadercmd", HTTP_GET, [](AsyncWebServerRequest *request) {
      if (!request->hasParam("cmd")) {
        request->send(400, "text/plain", "MISSING CMD");
        return;
      }
      String cmd = request->getParam("cmd")->value();
      DPRINTF("SV: Bootloader cmd: ");
      DPRINTLN(cmd);
      if (cmd == "dfu") requestSema.bootloaderMenu  = BLMENU_START;
      else if (cmd == "failsafe_fw") requestSema.bootloaderMenu = BLMENU_RESTORE_FW;
      else if (cmd == "failsafe_fpga") requestSema.bootloaderMenu = BLMENU_RESTORE_FPGA;
      else if (cmd == "sdcard") requestSema.bootloaderMenu = BLMENU_SDCARD_UPD;
      else if (cmd == "exit") requestSema.bootloaderMenu = BLMENU_EXIT;
      else {
        request->send(400, "text/plain", "UNKNOWN CMD");
        return;
      }
      request->send(200, "text/plain", "OK");
  });

   // Route for reset button
  server.on("/reset", HTTP_GET, [](AsyncWebServerRequest *request) {
      DPRINTLNF("SV: Index Reset Req");
      requestSema.reset = true; // Flag setzen, um einen Reset anzufordern
      request->redirect("/"); 
  });

 // ------------------------------------------------------------------------------

  // Route for root / web page
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
    if (request->hasParam("delete")) {
      DPRINTLNF("SV: Index Delete Req");
      String value = request->getParam("delete")->value();
      LittleFS.remove(value);
      request->redirect("/");
    } else {
      DPRINTLNF("SV: Index Root Req");
      request->send(LittleFS , "/index.html", String(), false, html_processor_root);
    } 
  });

  // Route for board info web page
  server.on("/boardinfo.html", HTTP_GET, [](AsyncWebServerRequest *request) {
      DPRINTLNF("SV: Boardinfo Req");
      spi_xc_getBoardInfo(); // Fordert die Board-Info vom HX3 an
      request->send(LittleFS , "/boardinfo.html", String(), false, html_processor_boardinfo);
  });

  // Gibt die auf boardinfo.html geänderten Werte (Username, Lizenzen) zurück
  server.on("/saveboardinfo", HTTP_GET, [](AsyncWebServerRequest *request) {
      String username = request->hasParam("username") ? request->getParam("username")->value() : String();
      uint32_t licenceOrgan = request->hasParam("lic_organ") ? strtoul(request->getParam("lic_organ")->value().c_str(), nullptr, 10) : 0;
      uint32_t licenceExtd = request->hasParam("lic_extd") ? strtoul(request->getParam("lic_extd")->value().c_str(), nullptr, 10) : 0;
      DPRINTF("SV: Save Boardinfo, user: ");
      DPRINT(username);
      DPRINTF(", organ: ");
      DPRINT(licenceOrgan);
      DPRINTF(", extd: ");
      DPRINTLN(licenceExtd);
      // Werte an den Master übertragen
      spi_xc_sendstringcmd("9950=" + String(licenceOrgan), 250); 
      spi_xc_sendstringcmd("9951=" + String(licenceExtd), 250); 
      spi_xc_sendstringcmd("9990=\"" + username + "\"", 250); 
      request->send(200, "text/plain", "OK");
  });
}

#endif
