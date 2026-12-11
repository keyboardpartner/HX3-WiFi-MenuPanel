#ifndef OASERVER_h
#define OASERVER_h

// #############################################################################
//
//       __ ________  _____  ____  ___   ___  ___
//      / //_/ __/\ \/ / _ )/ __ \/ _ | / _ \/ _ \
//     / ,< / _/   \  / _  / /_/ / __ |/ , _/ // /
//    /_/|_/___/_  /_/____/\____/_/_|_/_/|_/____/
//      / _ \/ _ | / _ \/_  __/ |/ / __/ _ \
//     / ___/ __ |/ , _/ / / /    / _// , _/
//    /_/  /_/ |_/_/|_| /_/ /_/|_/___/_/|_|
//
// ESP32-basierter FPGA-Loader mit Webinterface und LCD-MenÜ
// Für KBP MenuPanel LCD 16x2 mit I2C, aber auch mit anderen Displays kompatibel
// und als Basis für andere Projekte mit ähnlichen Anforderungen nutzbar
// (c) KeyboardPartner UG & C. Meyer 03/2026
//
// #############################################################################

// Web server, split into parts (all included below, in this order):
//   server_wifi.h           WLAN connect (AP/STA), OTA callbacks
//   server_upload.h         file upload handlers (LittleFS, HX3 QSPI dataflash)
//   server_html.h           HTML template processors, parameter file helpers
//   server_routes_system.h  index, WLAN setup, uploads, bootloader, board info
//   server_routes_params.h  parameter pages
//   server_routes_panels.h  upper/lower/pedal manual pages

#include <Arduino.h>
#include <LittleFS.h>
#include <WiFi.h>
#include <WiFiClient.h>
// Server
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include "global_vars.h"
#ifdef USE_OTA
  #include <ElegantOTA.h> // https://docs.elegantota.pro/
#endif
#include "fpga_config.h"
#include "dataflash.h"
#include "files.h"
#include "menu_items.h"
#include "drawing.h"

// #define DEBUG_JSON  // JSON Dump for debugging purposes

#ifdef DEBUG_JSON
  #define DJSPRINT(...)    Serial.print(__VA_ARGS__)
  //OR, #define DJSPRINT(args...)    Serial.print(args)
  #define DJSPRINTLN(...)  Serial.println(__VA_ARGS__)
  #define DJSPRINTF(...)    Serial.print(F(__VA_ARGS__))
  #define DJSPRINTLNF(...) Serial.println(F(__VA_ARGS__)) //printing text using the F macro
#else
  #define DJSPRINT(...)     //blank line
  #define DJSPRINTLN(...)   //blank line
  #define DJSPRINTF(...)    //blank line
  #define DJSPRINTLNF(...)  //blank line
#endif

// Create AsyncWebServer object on port 80
AsyncWebServer server(80);
WiFiClient client;

int currentParamPage = 0;

#include "server_wifi.h"
#include "server_upload.h"
#include "server_html.h"
#include "server_routes_system.h"
#include "server_routes_params.h"
#include "server_routes_panels.h"

// ###############################################################################
//
//    #### ##    ## #### ######## 
//     ##  ###   ##  ##     ##    
//     ##  ####  ##  ##     ##    
//     ##  ## ## ##  ##     ##    
//     ##  ##  ####  ##     ##    
//     ##  ##   ###  ##     ##    
//    #### ##    ## ####    ##    
//
// ###############################################################################

void notFound(AsyncWebServerRequest *request) {
  request->send(404, "text/plain", "NOT FOUND");
}

void init_server() {
  // In setup() aufrufen
  // Handler für Webseiten-Requests installieren
  DPRINTLNF("SV: Installing Server Handlers");

  server_add_upload_guard();
  server_routes_system();
  server_routes_params();
  server_routes_panels();

  server.onNotFound(notFound);
  
  // andere Dateien, Grafiken
  server.serveStatic("/", LittleFS, "/");

#ifdef USE_OTA
  ElegantOTA.begin(&server); // Start ElegantOTA
  // ElegantOTA callbacks
  ElegantOTA.onStart(onOTAStart);
  ElegantOTA.onProgress(onOTAProgress);
  ElegantOTA.onEnd(onOTAEnd);
#else
  // Kein OTA verfügbar: /update leitet auf die Startseite mit Warnung um
  server.on("/update", HTTP_GET, [](AsyncWebServerRequest *request) {
    DPRINTLNF("SV: Update Req, OTA not available");
    request->redirect("/?ota_unavailable=1");
  });
#endif
  server.begin(); // Start server
  Serial.println(F("SV: Done."));
}

#endif
