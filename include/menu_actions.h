#ifndef Menu_Actions_h
#define Menu_Actions_h

// Menu action routines: save presets/voices/settings, preset name, board info.
// Included by menu_items.h

void savePreset() {
  int16_t presetNumber = hx3EditArray[currentMenuEntry.editArrayIdx]; // Aktuelle Preset-Nummer aus dem Edit-Array lesen
  drawEnterNumber("Save Preset to", &presetNumber, 0, 99);
  hx3EditArray[currentMenuEntry.editArrayIdx] = presetNumber; // Aktualisierte Preset-Nummer zurück ins Edit-Array schreiben
  spi_xc_binarycmd(900, presetNumber, 150); // Save-Befehl an HX3 senden
  displayMainPage();
}

void enterPresetName() { 
  char presetName[14]; // Buffer für den Preset-Namen (16 Zeichen + Nullterminator)
  memset(presetName, 32, sizeof(presetName)); // Buffer initialisieren
  presetName[13] = '\0'; // Sicherstellen, dass der String nullterminiert ist
  strcpy(presetName, (char*)hx3EditArray + 192); // Aktuellen Preset-Namen aus dem Edit-Array lesen
  drawEnterText("Enter Preset Name", presetName); // Funktion zum Eingeben von Text aufrufen
  strcpy(hx3PresetName, presetName); // Aktualisierten Preset-Namen in hx3PresetName speichern
  displayMainPage();
}

void saveWifi() {
  drawCenterMsgTimeout("WIFI mode saved", "Restarting", MSG_DISPLAY_TIME, DB_INFO_OK);
  saveCredentials(); // WiFi-Einstellungen speichern, damit sie nach einem Neustart erhalten bleiben
  requestSema.reconnect = true; // Signalisiert dem Hauptloop, dass eine WiFi-Neuverbindung erforderlich ist
}

void saveUpper() {
  int16_t voiceNumber = hx3EditArray[currentMenuEntry.editArrayIdx]; // Aktuelle Voice-Nummer aus dem Edit-Array lesen
  drawEnterNumber("Save Upper to", &voiceNumber, 0, 15);
  hx3EditArray[currentMenuEntry.editArrayIdx] = voiceNumber; // Aktualisierte Voice-Nummer zurück ins Edit-Array schreiben
  spi_xc_binarycmd(901, voiceNumber, 150); // Save-Befehl an HX3 senden
  displayMainPage();
}

void saveLower() { 
  int16_t voiceNumber = hx3EditArray[currentMenuEntry.editArrayIdx]; // Aktuelle Voice-Nummer aus dem Edit-Array lesen
  drawEnterNumber("Save Lower to", &voiceNumber, 0, 15);
  hx3EditArray[currentMenuEntry.editArrayIdx] = voiceNumber; // Aktualisierte Voice-Nummer zurück ins Edit-Array schreiben
  spi_xc_binarycmd(902, voiceNumber, 150); // Save-Befehl an HX3 senden
  displayMainPage();
}

void savePedal() { 
  int16_t voiceNumber = hx3EditArray[currentMenuEntry.editArrayIdx]; // Aktuelle Voice-Nummer aus dem Edit-Array lesen
  drawEnterNumber("Save Pedal to", &voiceNumber, 0, 15);
  hx3EditArray[currentMenuEntry.editArrayIdx] = voiceNumber; // Aktualisierte Voice-Nummer zurück ins Edit-Array schreiben
  spi_xc_binarycmd(903, voiceNumber, 150); // Save-Befehl an HX3 senden
  displayMainPage();
}

void saveOrgan() { 
  int16_t organNumber = hx3EditArray[currentMenuEntry.editArrayIdx]; // Aktuelle Voice-Nummer aus dem Edit-Array lesen
  drawEnterNumber("Save Organ to", &organNumber, 0, 15);
  hx3EditArray[currentMenuEntry.editArrayIdx] = organNumber; // Aktualisierte Voice-Nummer zurück ins Edit-Array schreiben
  spi_xc_binarycmd(908, organNumber, 150); // Save-Befehl an HX3 senden
  displayMainPage();
}

void saveSpeaker() { 
  int16_t speakerNumber = hx3EditArray[currentMenuEntry.editArrayIdx]; // Aktuelle Voice-Nummer aus dem Edit-Array lesen
  drawEnterNumber("Save Speaker to", &speakerNumber, 0, 15);
  hx3EditArray[currentMenuEntry.editArrayIdx] = speakerNumber; // Aktualisierte Voice-Nummer zurück ins Edit-Array schreiben
  spi_xc_binarycmd(909, speakerNumber, 150); // Save-Befehl an HX3 senden
  displayMainPage();
}

void saveDefaults() { 
  drawCenterMsgTimeout("Defaults saved", "", MSG_DISPLAY_TIME, DB_INFO_OK);
  spi_xc_binarycmd(905, 1, 150); // Save-Befehl an HX3 senden
  displayMainPage();
}

void saveSystemInits() { 
  drawCenterMsgTimeout("Inits saved", "", MSG_DISPLAY_TIME, DB_INFO_OK);
  spi_xc_binarycmd(906, 1, 150); // Save-Befehl an HX3 senden
  displayMainPage();
}

void requestBoardInfo() { 
  DPRINTLNF("Requesting board info");
  spi_xc_getBoardInfo(); // Fordert die Board-Info vom HX3 an
  drawBoardInfo();
  encoder.waitReleased(0);
  encoder.waitPressed(0);
  drawWifiInfo();
  encoder.waitReleased(0);
  encoder.waitPressed(0);
  displayMainPage();
}

#endif
