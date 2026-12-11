#ifndef SERVER_UPLOAD_h
#define SERVER_UPLOAD_h

// File upload handlers (LittleFS and HX3 SPI/QSPI dataflash).
// Part of the web server, included by server.h

// ##############################################################################
//
//     ######  ######## ########  ##     ## ######## ########
//    ##    ## ##       ##     ## ##     ## ##       ##     ##
//    ##       ##       ##     ## ##     ## ##       ##     ##
//     ######  ######   ########  ##     ## ######   ########
//          ## ##       ##   ##    ##   ##  ##       ##   ##
//    ##    ## ##       ##    ##    ## ##   ##       ##    ##
//     ######  ######## ##     ##    ###    ######## ##     ##
//
// ##############################################################################
//
//    ##     ## ########  ##        #######     ###    ########  
//    ##     ## ##     ## ##       ##     ##   ## ##   ##     ## 
//    ##     ## ##     ## ##       ##     ##  ##   ##  ##     ## 
//    ##     ## ########  ##       ##     ## ##     ## ##     ## 
//    ##     ## ##        ##       ##     ## ######### ##     ## 
//    ##     ## ##        ##       ##     ## ##     ## ##     ## 
//     #######  ##        ########  #######  ##     ## ########  
//                                                     
// ##############################################################################

void handleUpload(AsyncWebServerRequest *request, String filename, size_t index, uint8_t *data, size_t len, bool final) {
  // handles uploads to File System (LittleFS)
  static int chunkIndex = 0;
  static uint32_t start_time;
  if (!index) {
    // open the file on first call and store the file handle in the request object
    queueSmallMessage("WiFi Upload", "to FS"); // Anzeige erfolgt in loop()
    DPRINTF("SV: Upload Start: ");
    DPRINTLN(filename.c_str());
    start_time = millis();
    chunkIndex = 0;
    request->_tempFile = LittleFS.open("/" + filename, "w");
  }
  if (len) {
    // stream the incoming chunk to the opened file
    if (chunkIndex % 10 == 0) {
      char number_str[6];
      snprintf(number_str, sizeof(number_str), "%u", chunkIndex);
      queueSmallMessage("Chunk", number_str); // Anzeige erfolgt in loop()
    }
    request->_tempFile.write(data, len);
    chunkIndex++;
  }
  if (final) {
    // close the file handle as the upload is now done
    request->_tempFile.close();
    DPRINTF("SV: Upload to FS complete, size: ");
    DPRINT(index + len);
    DPRINTF(", duration: ");
    DPRINT(millis() - start_time);
    DPRINTLNF(" ms");
    queueSmallMessage("Upload", "complete"); // Anzeige erfolgt in loop()
  }
}

static bool dfUploadLastFileValid = true; // set at end of each /upload_df transfer; read by POST handler for redirect
static uint16_t dfUploadErrFlags = ERR_DF_OK;
static bool dfUploadBlocked = false; // true, wenn Upload wegen aktivem Bootloader abgewiesen wurde

void handleUpload_df(AsyncWebServerRequest *request, String filename, size_t index, uint8_t *data, size_t len, bool final) {
  // handles uploads to external SAM QSPI (WFU/DFU File) or FPGA Dataflash
  static int chunkIndex;
  static bool file_valid, is_dfu;
  static uint32_t start_time;
  static bool isQSPIready = false; // Flag, ob QSPI-Flash bereit ist, wird bei jedem Zugriff auf die Weboberfläche aktualisiert
  static int16_t file_index = -1; // Index des empfangenen Files in der Liste der bekannten Dateien, -1 = unbekannt
  if (!index) dfUploadBlocked = bootloaderFlags.active; // Entscheidung einmalig pro Upload treffen
  if (dfUploadBlocked) return; // Upload nur möglich, wenn Bootloader nicht aktiv ist; Daten werden verworfen
  if (!index) {
    // erster Chunk empfangen, Datei- und Zielinformationen ermitteln
    dfUploadBegin(); // ab jetzt gehört SPI/HX3 dem Upload, alle anderen Zugriffe werden blockiert
    queueSmallMessage("WiFi Upload", "to DF"); // Anzeige erfolgt in loop()
    dfUploadErrFlags = ERR_DF_OK;
    chunkIndex = 0;
    // filename.toUpperCase(); // Großschreibung für Vergleiche, z.B. mit ".WFU"
    is_dfu = filename.endsWith(".DFU") || filename.endsWith(".dfu"); // Bei DFU-Dateien müssen die Bytes paarweise getauscht werden, da sie im MSB-First-Format vorliegen
    file_valid = is_dfu || filename.endsWith(".bin") || filename.endsWith(".BIN");
    file_valid |= filename.endsWith(".dat") || filename.endsWith(".DAT");
    DPRINTF("SV: Upload file ");
    DPRINT(filename);
    start_time = millis();
    if (!is_dfu) {
      // ermitteln, ob Update-fähiges File in der Liste der bekannten Dateien vorhanden ist, 
      // um Zielblocknummer und DFUDL-Block anlegen zu können
      file_index = lookupFileName(filename.c_str());
      file_valid &= (file_index >= 0);
    }
    if (file_valid) {
      // Ziel QSPI-Dataflash
      DPRINTF(" to QSPI Block ");
      DPRINTLN(BLOCK_DSP_DFU);
      isQSPIready = spi_xc_qspi_activate();
      file_valid &= isQSPIready;
      if (!file_valid) dfUploadEnd(); // QSPI nicht bereit, SPI nicht für den Upload reserviert halten
      // DFUDL für 1 Datei anlegen, damit Bootloader sie später als DFU-Update erkennen kann
    } else {
      DPRINTLNF(" is not valid, skipped");
      dfUploadEnd(); // ungültige Datei, SPI wird nicht benötigt
    }
  }
  if (len || final) {
    if (index && !dfUploadRunning) file_valid = false; // Upload wurde vom Watchdog abgebrochen, Rest verwerfen
    if (file_valid) dfUploadTouch(); // Lebenszeichen für den Stall-Watchdog
    // stream the incoming chunk to QSPI write 
    if (file_valid && isQSPIready) {
      if (chunkIndex % 10 == 0) {
        char number_str[6];
        snprintf(number_str, sizeof(number_str), "%u", chunkIndex);
        queueSmallMessage("Chunk", number_str); // Anzeige erfolgt in loop()
      }
      dfUploadErrFlags |= qspi_flash_dfu_chunk(data, index, len, final, true); // Daten direkt auf QSPI flashen
    }
    chunkIndex++;
  }

  if (final) {
    // upload is now done
    if (file_valid) {
      if (!isQSPIready) {
        DPRINTLNF("SV: QSPI was not ready, upload failed");
        dfUploadErrFlags |= ERR_DF_WRITE;
        spi_xc_qspi_deactivate(); // SPI für DF-Zugriff deaktivieren
      } else {
        DPRINTLNF("");
        DPRINTF("SV: Upload to QSPI complete, size: ");
        DPRINT(index + len);
        DPRINTF(", duration: ");
        DPRINT(millis() - start_time);
        DPRINTLNF(" ms");
        // Bei Nicht-DFU-Dateien, z.B. .bin, wird zusätzlich ein DFUDL-Block mit Zielblocknummer angelegt, damit Bootloader die Datei später als DFU-Update erkennen kann
        qspi_flash_dfudl(file_index, false);
        dfUploadLastFileValid = file_valid; // signal result to POST completion handler
        spi_xc_qspi_deactivate(); // SPI für DF-Zugriff deaktivieren
        qspi_notify_update(file_index, is_dfu);
      }
    }
    dfUploadEnd(); // SPI/HX3 wieder für alle freigeben
    queueSmallMessage("Upload", "complete"); // Anzeige erfolgt in loop()
  }
}

// Wird in loop() aufgerufen. Liefert true, solange ein Upload zur SPI-Flash läuft (SPI/HX3 gehören dann dem Upload).
// Ein Upload, der länger als DF_UPLOAD_STALL_MS keine Daten mehr liefert (z.B. Verbindung abgebrochen), wird beendet
// und die QSPI-Flash wieder an die MCU zurückgegeben.
bool dfUploadInProgress() {
  if (!dfUploadRunning) return false;
  if (millis() - dfUploadLastActivity > DF_UPLOAD_STALL_MS) {
    DPRINTLNF("SV: Upload stalled, aborted");
    dfUploadEnd(); // zuerst freigeben, sonst würde der Aufruf unten durch die Sperre blockiert
    spi_xc_qspi_deactivate(); // SPI für DF-Zugriff deaktivieren
    queueSmallMessage("Upload", "aborted");
    return false;
  }
  return true;
}

#endif
