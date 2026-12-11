#ifndef SERVER_ROUTES_PANELS_h
#define SERVER_ROUTES_PANELS_h

// Web server routes for the upper, lower and pedal manual pages (pages, JSON, setters, presets).
// Part of the web server, included by server.h

void server_routes_panels() {
  // Routes for upper, lower and pedal web pages
  server.on("/upper.html", HTTP_GET, [](AsyncWebServerRequest *request) {
      if (redirectIfBootloader(request)) return;
      DPRINTLNF("SV: Upper Req");
      request->send(LittleFS , "/upper.html", String(), false);
  });

  server.on("/lower.html", HTTP_GET, [](AsyncWebServerRequest *request) {
      if (redirectIfBootloader(request)) return;
      DPRINTLNF("SV: Lower Req");
      request->send(LittleFS , "/lower.html", String(), false);
  });

  server.on("/pedal.html", HTTP_GET, [](AsyncWebServerRequest *request) {
      if (redirectIfBootloader(request)) return;
      DPRINTLNF("SV: Pedal Req");
      request->send(LittleFS , "/pedal.html", String(), false);
  });

  // Return current HX3 values for the upper manual page as JSON:
  server.on("/getupper_json", HTTP_GET, [](AsyncWebServerRequest *request) {
    DJSPRINTLNF("SV: Upper JSON req");
    // Array mit aktuellen Werten vom HX3 füllen, damit die Weboberfläche immer die aktuellen Werte anzeigt
    // cached=1 (Polling): kein SPI-Zugriff, nur die zuletzt vom HX3 empfangenen Werte liefern
    if (!request->hasParam("cached")) spi_xc_getEditArray(250); 
    String json = "{";
    for (int i = 0; i < 9; i++) {
      json += "\"db" + String(i) + "\":" + String(hx3EditArray[i]/15);
      json += ",";
    }
    for (int i = 128; i < 134; i++) {
      json += "\"sw" + String(i) + "\":" + String(hx3EditArray[i] != 0 ? 1 : 0); // Switches als 0 oder 1 zurückgeben
      json += ",";
    }
    json += "\"kn264\":" + String(hx3EditArray[264]);
    json += ",\"upper_voice\":" + String(hx3EditArray[269] & 0x0F); // active upper voice preset, 0..11
    json += ",\"preset\":" + String(hx3EditArray[268] & 0x0F); // current overall preset, 0..15
    json += ",\"rev\":" + String(editArrayRev); // ändert sich, wenn neue Daten vom HX3 empfangen wurden
    json += "}";
    DJSPRINTLN(json); // TEST
    request->send(200, "application/json", json); 
  });

  // Return current HX3 values for the lower manual page as JSON:
  server.on("/getlower_json", HTTP_GET, [](AsyncWebServerRequest *request) {
    DJSPRINTLNF("SV: Lower JSON req");
    if (!request->hasParam("cached")) spi_xc_getEditArray(250); 
    String json = "{";
    for (int i = 16; i < 25; i++) {
      json += "\"db" + String(i) + "\":" + String(hx3EditArray[i]/15);
      json += ",";
    }
    json += "\"lower_voice\":" + String(hx3EditArray[270] & 0x0F); // active lower voice preset, 0..11
    json += ",\"rev\":" + String(editArrayRev);
    json += "}";
    DJSPRINTLN(json); // TEST
    request->send(200, "application/json", json); 
  });

  // Return current HX3 values for the pedal page as JSON:
  server.on("/getpedal_json", HTTP_GET, [](AsyncWebServerRequest *request) {
    DJSPRINTLNF("SV: Pedal JSON req");
    if (!request->hasParam("cached")) spi_xc_getEditArray(250); 
    String json = "{";
    for (int i = 0; i < PEDAL_DB_COUNT; i++) {
      json += "\"db" + String(pedalDbIdx[i]) + "\":" + String(hx3EditArray[pedalDbIdx[i]]/15);
      json += ",";
    }
    json += "\"pedal_voice\":" + String(hx3EditArray[PEDAL_PRESET_IDX] & 0x0F); // active pedal voice preset, 0..11
    json += ",\"rev\":" + String(editArrayRev);
    json += "}";
    DJSPRINTLN(json); // TEST
    request->send(200, "application/json", json); 
  });

  server.on("/setupper", HTTP_GET, [](AsyncWebServerRequest *request) {
    // Set HX3 value from upper manual page: sw, kn or db, plus val
    // TODO: upper specific functionality
    panelSetValues(request);
    request->send(200, "text/plain", "OK"); 
    requestSema.redrawOrgan = true; // nach jedem Setzen eines Werts Organ neu zeichnen
  });

  server.on("/setlower", HTTP_GET, [](AsyncWebServerRequest *request) {
    // Set HX3 value from lower manual page: sw, kn or db, plus val
    // TODO: lower specific functionality
    panelSetValues(request);
    request->send(200, "text/plain", "OK"); 
    requestSema.redrawOrgan = true;
  });

  server.on("/setpedal", HTTP_GET, [](AsyncWebServerRequest *request) {
    // Set HX3 value from pedal page: sw, kn or db, plus val
    // TODO: pedal specific functionality
    panelSetValues(request);
    request->send(200, "text/plain", "OK"); 
    requestSema.redrawOrgan = true;
  });

  // Save preset immediately: /savepreset?pr=xx
  server.on("/savepreset", HTTP_GET, [](AsyncWebServerRequest *request) {
    if (request->hasParam("pr") ) {
      int pr = request->getParam("pr")->value().toInt();
      DPRINTF("SV: Save Preset to ");
      DPRINTLN(pr);
      hx3EditArray[268] = pr;
      spi_xc_binarycmd(900, pr, 250); // Save preset to HX3 immediately
    }
    request->send(200, "text/plain", "OK"); 
  });

  // "Save Voice" buttons, no functionality yet
  server.on("/saveupper", HTTP_GET, [](AsyncWebServerRequest *request) {
    int pr = hx3EditArray[269] & 0x0F;
    DPRINTF("SV: Save Upper to ");
    DPRINTLN(pr);
    spi_xc_binarycmd(901, pr, 250);
    request->send(200, "text/plain", "OK"); 
  });

  server.on("/savelower", HTTP_GET, [](AsyncWebServerRequest *request) {
    int pr = hx3EditArray[270] & 0x0F;
    DPRINTF("SV: Save Lower to ");
    DPRINTLN(pr);
    spi_xc_binarycmd(902, pr, 250);
    request->send(200, "text/plain", "OK"); 
  });

  server.on("/savepedal", HTTP_GET, [](AsyncWebServerRequest *request) {
    int pr = hx3EditArray[271] & 0x0F;
    DPRINTF("SV: Save Pedal to ");
    DPRINTLN(pr);
    spi_xc_binarycmd(903, pr, 250);
    request->send(200, "text/plain", "OK"); 
  });


  server.on("/setpresetupr", HTTP_GET, [](AsyncWebServerRequest *request) {
    // Set active upper voice preset (0..11)
    if (!request->hasParam("pr")) {
      request->send(400, "text/plain", "BAD REQUEST");
      return;
    }
    int pr = request->getParam("pr")->value().toInt();
    if (pr < 0 || pr > 11) {
      request->send(400, "text/plain", "OUT OF RANGE");
      return;
    }
    hx3EditArray[269] = (pr & 0x0F);
    #ifdef DEBUG
      Serial.printf("SV: Panel upper preset=%d\r\n", pr);
    #endif
    spi_xc_binarycmd(1269, hx3EditArray[269]);
    request->send(200, "text/plain", "OK");
    requestSema.redrawOrgan = true; // nach jedem Setzen eines Werts Organ neu zeichnen, damit die Weboberfläche immer den aktuellen Zustand anzeigt, auch wenn er ja eigentlich erst durch einen Klick auf "Apply" an den HX3 gesendet werden könnte
  });

  server.on("/setpresetlwr", HTTP_GET, [](AsyncWebServerRequest *request) {
    // Set active lower voice preset (0..11)
    if (!request->hasParam("pr")) {
      request->send(400, "text/plain", "BAD REQUEST");
      return;
    }
    int pr = request->getParam("pr")->value().toInt();
    if (pr < 0 || pr > 11) {
      request->send(400, "text/plain", "OUT OF RANGE");
      return;
    }
    hx3EditArray[270] = (pr & 0x0F);
    #ifdef DEBUG
      Serial.printf("SV: Panel lower preset=%d\r\n", pr);
    #endif
    spi_xc_binarycmd(1270, hx3EditArray[270]);
    request->send(200, "text/plain", "OK");
    requestSema.redrawOrgan = true; // nach jedem Setzen eines Werts Organ neu zeichnen, damit die Weboberfläche immer den aktuellen Zustand anzeigt, auch wenn er ja eigentlich erst durch einen Klick auf "Apply" an den HX3 gesendet werden könnte
  });

  server.on("/setpresetped", HTTP_GET, [](AsyncWebServerRequest *request) {
    // Set active pedal voice preset (0..11)
    if (!request->hasParam("pr")) {
      request->send(400, "text/plain", "BAD REQUEST");
      return;
    }
    int pr = request->getParam("pr")->value().toInt();
    if (pr < 0 || pr > 11) {
      request->send(400, "text/plain", "OUT OF RANGE");
      return;
    }
    hx3EditArray[PEDAL_PRESET_IDX] = (pr & 0x0F);
    #ifdef DEBUG
      Serial.printf("SV: Panel pedal preset=%d\r\n", pr);
    #endif
    spi_xc_binarycmd(1000 + PEDAL_PRESET_IDX, hx3EditArray[PEDAL_PRESET_IDX]);
    request->send(200, "text/plain", "OK");
    requestSema.redrawOrgan = true;
  });
}

#endif
