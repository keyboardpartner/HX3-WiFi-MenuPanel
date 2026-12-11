#ifndef SERVER_ROUTES_PARAMS_h
#define SERVER_ROUTES_PARAMS_h

// Web server routes for the HX3 parameter pages (params.html, params_N.txt lists).
// Part of the web server, included by server.h

// ###############################################################################
// HX3 PARAM PAGES
// ###############################################################################

void server_routes_params() {
  // Route for params web page
  server.on("/params.html", HTTP_GET, [](AsyncWebServerRequest *request) {
      if (redirectIfBootloader(request)) return;
      DPRINTLNF("SV: Params Req");
      request->send(LittleFS , "/params.html", String(), false);
  });

  // Standard GET requests from navigation buttons, input fields
  server.on("/navbutton", HTTP_GET, [](AsyncWebServerRequest *request) {
    if (redirectIfBootloader(request)) return;
    if (request->hasParam("param_page")) {
      // Set current page for parameter editor
      int page = request->getParam("param_page")->value().toInt();
      if (page < 0 || page > 9) {
        request->send(400, "text/plain", "OUT OF RANGE");
        return;
      }
      currentParamPage = page;
    }
    if (request->hasParam("param_prev")) {
      // Previous page button clicked
      if (currentParamPage > 0) currentParamPage--;
    }
    if (request->hasParam("param_next")) {
      // Next page button clicked
      if (currentParamPage < 9) currentParamPage++;
    }
    DPRINTF("SV: Navbutton Page=");
    DPRINTLN(currentParamPage);
    request->redirect("/params.html"); // reload same page
  });
 
  // Return current HX3 param values as JSON:
  server.on("/getparams_json", HTTP_GET, [](AsyncWebServerRequest *request) {
    // Array mit aktuellen Werten vom HX3 füllen, damit die Weboberfläche immer die aktuellen Werte anzeigt
    spi_xc_getEditArray(250);
    spi_xc_getExtendedArray(250);
    ParamInfo paramInfo;
    DPRINTLNF("SV: Params JSON req");
    String json = "[\r\n";
    String value_str = "0";
    String file_name = "/params_" + String(currentParamPage) + ".txt";
    String line = "";
    String param_str = "";
    File file = LittleFS.open(file_name, "r");
    do  {
      if (!getLineFromFile(file, line)) break; // keine Zeile mehr, abbrechen
      if (extractValues(line, ';', paramInfo) < 3) break; // ungültige Zeile, abbrechen
      if (paramInfo.param[0] == '#') {
        param_str = "\"#\""; // muss in "" stehen!
      } else { // kein Header
        param_str = String(paramInfo.param); // z.B. "1495"
        int param = atoi(paramInfo.param); // z.B. 1495
        int value = getParamValue(param);
        value_str = String(value); 
      }
      json += "{\"param\":" + param_str + ",\"desc\":\"" + String(paramInfo.desc) 
          + "\",\"value\":" + value_str + ",\"max\":" 
          + String(paramInfo.max) + ",\"type\":\"" + String(paramInfo.type) + "\"}";
      json += ",\r\n";
    } while (true);
    file.close();
    json += "\r\n{\"page\":" + String(currentParamPage) + "}\r\n]";
    DJSPRINTLN(json); // TEST
    request->send(200, "application/json", json); 
  });

  server.on("/setparval", HTTP_GET, [](AsyncWebServerRequest *request) {
    // Set HX3 Board Parameter value
    if (!request->hasParam("param") || !request->hasParam("val")) {
      request->send(400, "text/plain", "BAD REQUEST");
      return;
    }
    int val = request->getParam("val")->value().toInt();
    int param = request->getParam("param")->value().toInt();
    DJSPRINTLNF("SV: Param page /setparval");
    setParamValue(param, val);
    spi_xc_binarycmd(param, val); 
    request->send(200, "text/plain", "OK"); 
  });
}

#endif
