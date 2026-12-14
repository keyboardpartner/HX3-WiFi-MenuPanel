#ifndef Menu_Screensaver_h
#define Menu_Screensaver_h

// Screen saver control: start, save mode, dispatch from loop().
// Included by menu_items.h

#ifdef ENABLE_SCREENSAVER
static uint8_t screensaverMode = 0;          // beim Start aus settings.screenSaver übernommen
static uint32_t screensaverLastStep = 0;     // millis() des letzten Schritts
static uint16_t screensaverStepMs = 20;      // Mindestabstand zwischen zwei Schritten
#endif

// Startet den in settings.screenSaver gewählten Bildschirmschoner, kehrt sofort zurück.
// Weitergeführt wird er von screenSaverDispatch() in loop().
void startScreenSaver() {
  #ifdef ENABLE_SCREENSAVER
  screensaverMode = settings.screenSaver;
  screensaverStepMs = 20;
  switch (screensaverMode) {
    case 1:
      sf_start();
      break;
    case 2:
      gl_start();
      screensaverStepMs = GEN_DELAY;
      break;
    case 3:
      mb_start();
      screensaverStepMs = 0; // so schnell wie möglich, jeweils nur eine Spalte pro Schritt
      break;
    case 4:
      ac_start();
      break;
    default:
      return; // kein Bildschirmschoner gewählt
  }
  screensaverLastStep = millis();
  screensaverEndRequest = false;
  screensaverActive = true;
  #endif
}

void saveScreenSaver() {
  drawCenterMsg("Screen Saver", "mode saved", DB_INFO_OK);
  settings.screenSaver = hx3EditArray[currentMenuEntry.editArrayIdx]; // Aktuellen Bildschirmschoner-Modus aus dem Edit-Array Dummy (496) lesen
  saveCredentials(); // WiFi-Einstellungen speichern, damit sie nach einem Neustart erhalten bleiben
  delay(MSG_DISPLAY_TIME);
  startScreenSaver();
  if (!screensaverActive) displayMainPage(); // kein Bildschirmschoner gestartet
}

// Wird in loop() aufgerufen:
// - beendet einen aktiven Bildschirmschoner auf Anforderung (endScreensaver()) und zeichnet die Hauptseite neu
// - führt einen aktiven Bildschirmschoner um einen Schritt weiter
// - startet den Bildschirmschoner, wenn screensaverTimeout ms lang keine Bedienung erfolgte
void screenSaverDispatch() {
  #ifdef ENABLE_SCREENSAVER
  if (screensaverEndRequest) {
    screensaverEndRequest = false;
    if (screensaverActive) {
      screensaverActive = false;
      requestSema.fullRedraw = true;
    }
    lastUserInputTime = millis();
    return;
  }

  if (screensaverActive) {
    if (millis() - screensaverLastStep < screensaverStepMs) return;
    screensaverLastStep = millis();
    switch (screensaverMode) {
      case 1: sf_step(); break;
      case 2: gl_step(); break;
      case 3: mb_step(); break;
      case 4: ac_step(); break;
    }
    return;
  }

  if (encoder.getButtons()) lastUserInputTime = millis(); // gedrückte Taste zählt als Bedienung
  if (settings.screenSaver == 0 || bootloaderFlags.active || bootloaderFlags.busy || fullRedrawTimeoutActive || refreshTimeoutActive) {
    lastUserInputTime = millis(); // Timer läuft nur, wenn der Bildschirmschoner erlaubt ist
    return;
  }
  if (millis() - lastUserInputTime >= screensaverTimeout) startScreenSaver();
  #endif
}

#endif
