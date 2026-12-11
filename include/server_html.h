#ifndef SERVER_HTML_h
#define SERVER_HTML_h

// HTML template processors and request/parameter helpers.
// Part of the web server, included by server.h

// ##############################################################################
//
//    ########   #######   #######  ######## 
//    ##     ## ##     ## ##     ##    ##    
//    ##     ## ##     ## ##     ##    ##    
//    ########  ##     ## ##     ##    ##    
//    ##   ##   ##     ## ##     ##    ##    
//    ##    ##  ##     ## ##     ##    ##    
//    ##     ##  #######   #######     ##    
//                                                     
// ##############################################################################

String html_processor_root(const String &var) {
  // Werte für Webpage senden, so durch Platzhalter angefordert
  if (var == "STA_SSID") {
    return String(settings.ssid);
  } else if (var == "STA_PASSWORD") {
    return String(settings.password);
  } else if (var == "STA_MODE") {
    if (settings.wifiMode == 1)
      return "checked"; // oder gar nicht, "value" geht nicht!
    else
      return String();
  } else if (var == "DIRECTORY") {
    // Directory-Tabellenzeilen <tr></tr> schicken
    String dirList = "";
    File root = LittleFS.open("/");
    File file = root.openNextFile();
    String filename;
    while (file) {
      filename = file.name();
      // dirList = dirList + "<a href=\"" + file.name() + "\">" + file.name() + "</a> (" + file.size() + " Bytes)<br>";
      dirList = dirList + "<tr><td class=\"link\" style=\"width: 200px\"><a href=\"" + filename + "\">" + filename + "</a></td>";
      dirList = dirList + "<td style=\"width: 100px\"><small>" + file.size() + " Bytes</small></td><td>";
      if ((filename != "index.html") && (filename != "style.css.gz"))
        dirList = dirList + "<a href=\"/?delete=/" + filename + "\">Delete</a>";
      dirList = dirList + "</td></tr>\r\n";
      file = root.openNextFile();
    }
    // Belegten und freien Speicher des Dateisystems anzeigen
    size_t fsTotal = LittleFS.totalBytes();
    size_t fsUsed = LittleFS.usedBytes();
    dirList = dirList + "<tr class=\"firstline\"><td colspan=\"3\">Used: " + fsUsed + " Bytes, Free: " + (fsTotal - fsUsed)
              + " Bytes <small>(Total: " + fsTotal + " Bytes)</small></td></tr>\r\n";
    return dirList;
  } else if (var == "BL_WARNING") {
    // Warnung im Header, solange der Bootloader des Masters aktiv ist
    if (bootloaderFlags.active)
      return "<p class=\"status-err\" style=\"display:block;\"><strong>Warning: Bootloader active!</strong></p>";
    return String();
  } else {
    return String();
  }
}

// Im Bootloader-Modus liefert der Master keine Daten, Parameter sind dann nicht änderbar:
// Seitenanforderung auf Startseite (mit Warnung) umleiten. Liefert true, wenn umgeleitet wurde.
static bool redirectIfBootloader(AsyncWebServerRequest *request) {
  if (!bootloaderFlags.active) return false;
  DPRINTLNF("Page request redirected, bootloader active");
  request->redirect("/");
  return true;
}

// Werte der boardInfo-Struktur für boardinfo.html
String html_processor_boardinfo(const String &var) {
  if (var == "BL_WARNING") {
    return html_processor_root(var);
  } else if (var == "BI_FWVERSION") {
    return String(boardInfo.FirmwareVersion, 3);
  } else if (var == "BI_FPGASERNUM") {
    return String(boardInfo.FPGAsernum);
  } else if (var == "BI_FPGAVERSION") {
    return String(boardInfo.FPGAversion, HEX);
  } else if (var == "BI_FPGALOADED") {
    return boardInfo.FPGAloaded ? "Yes" : "No";
  } else if (var == "BI_SCANDRIVER") {
    return String(boardInfo.ScanVersion, HEX) + "." + String(boardInfo.ScanRevision, HEX);
  } else if (var == "BI_SCANVALID") {
    return boardInfo.ScanValid ? "Yes" : "No";
  } else if (var == "BI_DSPVERSION") {
    return String(boardInfo.DSPversion >> 8, HEX) + "." + String(boardInfo.DSPversion & 0xFF, HEX);
  } else if (var == "BI_LICORGAN") {
    return String(boardInfo.LicenceOrgan);
  } else if (var == "BI_LICEXTD") {
    return String(boardInfo.LicenceExtd);
  } else if (var == "BI_LICORGANVALID") {
    return boardInfo.LicenceOrganValid ? "Yes" : "No";
  } else if (var == "BI_LICEXTDVALID") {
    return boardInfo.LicenceExtValid ? "Yes" : "No";
  } else if (var == "BI_USERNAME") {
    char name[sizeof(boardInfo.Username) + 1];
    memcpy(name, boardInfo.Username, sizeof(boardInfo.Username));
    name[sizeof(boardInfo.Username)] = 0; // Terminator sicherstellen
    String s = name;
    s.replace("&", "&amp;"); // für value="..." escapen
    s.replace("\"", "&quot;");
    s.replace("<", "&lt;");
    s.replace(">", "&gt;");
    return s;
  } else if (var == "BI_VALID") {
    return boardInfo.Valid ? "Yes" : "No";
  } else if (var == "BI_INITFLAG") {
    return String(boardInfo.InitFlag, HEX);
  }
  return String();
}


struct ParamInfo {
  char param[8]; // z.B. "1495"
  char desc[32]; // z.B. "Panel LED Brightness"
  char value[8]; // undefined
  char max[8]; // z.B. "127"
  char type[8]; // z.B. "trk"
};

int extractValues(String line, char separator, ParamInfo &paramInfo) {
  // CSV-String zerlegen und in ParamInfo-Struktur packen
  // Format des Strings: Param;Description;Value;Max;Type
  // Beispiel: 1495;Panel LED Brightness;15;trk
  // liefert TRUE wenn erfolgreich (alle 4 Felder vorhanden), FALSE wenn nicht
  int fieldCount = 0;
  String field = "";
  memset(&paramInfo, 0, sizeof(paramInfo)); // paramInfo zurücksetzen
  // Parse the line and split by separator
  for (int i = 0; i <= line.length(); i++) {
    // Check for separator or end of string
    if (i == line.length() || line[i] == separator) {   
      field.trim();
      // Process the field based on position
      if (fieldCount == 0) {
        field.toCharArray(paramInfo.param, sizeof(paramInfo.param));
      } else if (fieldCount == 1) {
        field.toCharArray(paramInfo.desc, sizeof(paramInfo.desc));
      } else if (fieldCount == 2) {
        field.toCharArray(paramInfo.max, sizeof(paramInfo.max));
      } else if (fieldCount == 3) {
        field.toCharArray(paramInfo.type, sizeof(paramInfo.type));
      }
      fieldCount++;
      field = "";
    } else {
      field += line[i];
    }
  }
  // return number of fields
  return fieldCount;
}

bool getLineFromFile(File &file, String &line) {
  char lineBuf[128]; // Hilfspuffer für Zeile aus Datei, z.B. für Parameterdatei
  line = String();
  int len = 0;
  while (file.available()) {
    len = file.readBytesUntil('\n', lineBuf, sizeof(lineBuf));
    if ((len > 0) && (len < sizeof(lineBuf))) {
      lineBuf[len] = '\0'; // Null-terminate the string
      line = String(lineBuf);
      return true;
    }
  }
  return false; // Return true if there's a last line without newline
}

// Pedal drawbars (16, 16H, 8, 8H, Sustain) and active pedal voice preset in hx3EditArray[]
const int PEDAL_DB_COUNT = 5;
const int pedalDbIdx[PEDAL_DB_COUNT] = {72, 73, 74, 75, 67};
const int PEDAL_PRESET_IDX = 271; // TODO: verify index of active pedal preset

void panelSetValues(AsyncWebServerRequest *request) {
  // Gemeinsame Auswertung der Parameter sw/kn/db + val der Panel-Seiten, Werte an HX3 senden
  if (!request->hasParam("val")) return;
  int val = request->getParam("val")->value().toInt();
  if (request->hasParam("sw")) {
    int sw = request->getParam("sw")->value().toInt();
    if (sw < 0 || sw >= (int)sizeof(hx3EditArray)) return;
    sw += 1000;
    setParamValue(sw, val != 0 ? 1 : 0);
    spi_xc_binarycmd(sw, val != 0 ? 1 : 0); // Switches als 0 oder 1 an HX3 senden, damit sie im HX3 als ON oder OFF ankommen
  }
  if (request->hasParam("kn")) {
    int kn = request->getParam("kn")->value().toInt();
    if (kn < 0 || kn >= (int)sizeof(hx3EditArray)) return;
    kn += 1000;
    setParamValue(kn, val);
    spi_xc_binarycmd(kn, val); // Knobs an HX3 senden
  }
  if (request->hasParam("db")) {
    int db = request->getParam("db")->value().toInt();
    if (db < 0 || db >= (int)sizeof(hx3EditArray)) return;
    val *= 16;
    if (val > 127) val = 127; // Clamp value to 7-bit range
    db += 1000;
    setParamValue(db, val);
    spi_xc_binarycmd(db, val); // Drawbars an HX3 senden
  }
}

#endif
