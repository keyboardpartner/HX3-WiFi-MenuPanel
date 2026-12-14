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
// ESP32 Web Interface for HX3.6 and HX3.7 Mainboards
// (c) KeyboardPartner UG & C. Meyer 03/2026
//
// #############################################################################

#include <Arduino.h>
#include <LittleFS.h>
#include <SPI.h>
#include "global_vars.h"

#include "fpga_config.h"
#include "spi_xchange.h"

#include "dataflash.h"
#include "server.h"
#include "parser.h"
#include "menu_items.h"
#include "twi_msg.h"
#include "drawing.h"


// Callback vom Encoder- und Button-Handler, um die Menü-Navigation und Werteänderungen zu steuern
void encoderCallback(int16_t delta) {
  lastUserInputTime = millis(); // Bedienung für Bildschirmschoner-Timeout
  if (screensaverActive) { // Bildschirmschoner beenden, der Weckimpuls selbst wird nicht als Bedienung ausgewertet
    endScreensaver();
    return;
  }
  if (bootloaderFlags.busy) return;
  if(editingOn) {
    changeValue(&currentMenuEntry, delta); // Wertänderung im aktuellen Menüpunkt vornehmen
  } else {
    switch (currentMenuState) {
      case s_inmainmenu:
        mainMenuItem += delta;
        if (bootloaderFlags.active) {
          mainMenuItem = MAIN_MENU_BL; // keep within bootload menu range when bootload menu is active
        } else {
          if (mainMenuItem < 0) mainMenuItem = 0;
          if (mainMenuItem >= MAIN_MENU_END) mainMenuItem = MAIN_MENU_END - 1; // except Bootloader menu
        }
        getSubMenuItems(mainMenuItem); // Submenü-Strings basierend auf der Auswahl im Hauptmenü aktualisieren
        break;
      case s_insubmenu:
        selectSubMenu(delta);// setzt activeMenuItem und currentMenuEntry
        break;
    }
  }
  getActiveItem();
  refreshMainPage(false);
}

// -----------------------------------------------------------------------------


// Up/Down-Buttons wechseln Menüeintrag, auch wenn im ValueChange-Mode
// Enter-Button Wechselt zwischen Menüeintrag und Value-Edit
// Doppelklick auf Enter-Button wechselt direkt zum Hauptmenü oder zum Untermenü, je nachdem
// Langer Druck auf Enter-Button löste die enterAction für diesen Menüpunkt aus
void buttonCallback(uint8_t button) {
  lastUserInputTime = millis(); // Bedienung für Bildschirmschoner-Timeout
  if (screensaverActive) { // Bildschirmschoner beenden, der Tastendruck selbst wird nicht ausgewertet
    if (button & 0x07) endScreensaver();
    return;
  }
  if (bootloaderFlags.busy) return;
  static uint32_t last_click_millis = 0; // Zeit des letzten Button-Klicks, um Doppelklicks oder langes Drücken zu erkennen
  bool timeout_occurred = (button & 0x80) != 0; // Flag, um zu verfolgen, ob der Autorepeat-Timeout erreicht wurde
  button = button & 0x07; // Nur die unteren 3 Bits verwenden, um die Button-Nummer zu bestimmen (1, 2 oder 4)
  if (button == 1) { // ENTER-Button
    if (bootloaderFlags.active) return; 
    uint32_t now = millis();
    bool double_clicked = ((now - last_click_millis) < 500); // Flag, um zu verfolgen, ob ein Doppelklick erkannt wurde
    if (bootloaderFlags.active)  {
      editingOn = false;
      getActiveItem();
      if (currentMenuEntry.enterAction != nullptr) {
        editingOn = false;
        refreshMainPage(true);
        currentMenuEntry.enterAction(); // Funktion aus Tabelle ausführen
        button = 0;
      }
    } else if (timeout_occurred) {
      // Enter-Timeout erreicht, timeoutAction() ausführen
      if (currentMenuEntry.timeoutAction != nullptr) {
        editingOn = false;
        refreshMainPage(true);
        currentMenuEntry.timeoutAction(); // Funktion aus Tabelle ausführen
        button = 0;
      }
    } else {
      // Kein Doppelklick und kein Timeout, hier regulären Klick verarbeiten
      editingOn = !editingOn; // Toggle des Editiermodus bei einfachem Klick
      switch (currentMenuState) {
        case s_inmainmenu:
          if (double_clicked) {
            getSubMenuItemIfAssigned();
          } else {
            getActiveItem();
            if (currentMenuEntry.enterAction != nullptr) {
              editingOn = false;
              refreshMainPage(true);
              currentMenuEntry.enterAction(); // Funktion aus Tabelle ausführen
              button = 0;
            }
          }
          break;
        case s_insubmenu:
          if (double_clicked) {
            currentMenuState = s_inmainmenu;
            getActiveItem();
          } else {
            getActiveItem();
            if (currentMenuEntry.enterAction != nullptr) {
              editingOn = false;
              refreshMainPage(true);
              currentMenuEntry.enterAction(); // Funktion aus Tabelle ausführen
              button = 0;
            }
          }
          break;
      }
    }
    last_click_millis = millis(); // Zeit des letzten Klicks aktualisieren, um Doppelklicks oder langes Drücken zu erkennen
  }

  if (button == 2) { // UP-Button
    if (bootloaderFlags.active) currentMenuState = s_insubmenu; 
    if ((currentMenuState == s_insubmenu) && (subMenuProperties[mainMenuItem].itemIndex > 0)) {
      selectSubMenu(-1);
    } else {
      if (!bootloaderFlags.active) {
          currentMenuState = s_inmainmenu;
          getActiveItem();
      }
    }
  }
  
  if (button == 4) { // DOWN-Button
    if (bootloaderFlags.active) currentMenuState = s_insubmenu; 
    if (currentMenuState == s_insubmenu) {
      selectSubMenu(1);
    } else if (currentMenuState == s_inmainmenu) {
      // Wenn im Hauptmenü und DOWN gedrückt wird, wechsle zum Submenü, falls vorhanden
      if (!bootloaderFlags.active) getSubMenuItemIfAssigned();
    }
  }

  if (button > 0) {
    if (currentMenuEntry.displayType == tm_none) {
      editingOn = false; // Wenn kein Wert zugeordnet ist, Editiermodus verlassen
    }
    if (bootloaderFlags.active) editingOn = false;
    refreshMainPage(false); // Aktualisiert die Anzeige, z.B. um die neuen Farben für Hauptmenü und Submenü zu berücksichtigen
  }
}

// #############################################################################
//
//    ##     ##    ###    #### ##    ## 
//    ###   ###   ## ##    ##  ###   ## 
//    #### ####  ##   ##   ##  ####  ## 
//    ## ### ## ##     ##  ##  ## ## ## 
//    ##     ## #########  ##  ##  #### 
//    ##     ## ##     ##  ##  ##   ### 
//    ##     ## ##     ## #### ##    ## 
//
// #############################################################################

void setup() {
  // put your setup code here, to run once:
  Serial.begin(115200);
  Serial.println(F("\r\nFPGA Loader ESP32"));
  // WICHTIG:
  // STM32 lässt nach Senden eines Bytes an einen nicht vorhandenen Slave die SCL-Leitung auf 0,
  // dann klappt die Initialisierung des I2C-Slaves ESP32 nicht.
  // Ggf. in esp32-hal-i2c-slave.c die Funktion i2c_slave_check_line_state ändern, 
  // damit Slave bedingungslos funktioniert: 
  // return true; //  mod to ignore line state in Zeile 635
  activeMenuItem= 0;
  Wire.begin((uint8_t)I2C_DEV_ADDR, 21, 22, 400000); // I2C mit Adresse 0x21 und Pins 21 (SDA) und 22 (SCL) initialisieren, 400kHz
  BtnMenuStatus = BLMENU_BOOTING; // Flag für MCU-Bootloader setzen
  Wire.slaveWrite(&BtnMenuStatus, 1); // pre-load status for the master to read
  Wire.onReceive(twi_onReceive);
  // Wire.onRequest(twi_onRequest); // erledigt jetzt TWI_ESPCMD_GETSTATUS

  loadCredentials();
  pinMode(ESP_595_STROBE, OUTPUT);
  // pinMode(ESP_ROTRY_LED, OUTPUT);
  // analogWriteResolution(8); // 8-Bit PWM-Auflösung für die LED einstellen
  // analogWriteFrequency(500); // PWM-Frequenz für die LED einstellen (z.B. 500 Hz)
  // analogWrite(ESP_ROTRY_LED, 128); // Set initial duty cycle to 50%
  // Initialize LittleFS
  if(LittleFS.begin(true)) {
    Serial.println(F("Mounting LittleFS done."));
  } else {
    Serial.println(F("Error mounting LittleFS"));
  }
  // showDirectory(); // SPIFFS-Verzeichnis anzeigen

  tft.init();
  tft.setRotation(TFT_ROTATION);  //The parameters are: 0, 1, 2, 3, representing the rotation of the screen 0°, 90°, 180°, 270°
  tft.setTextSize(1);
  encoder.setEncoderCallback(encoderCallback);
  encoder.setButtonCallback(buttonCallback);
  encoderTicker.attach_ms(2, []() { encoder.encoderISR(); }); // Ticker für Encoder-Handling, alle 2 ms
  if (DISPLAY_H == 142) {
    drawBMP("/splash142.bmp", 0, 0);
  } else if (DISPLAY_H == 170) {
    drawBMP("/splash170.bmp", 0, 0);
  } else {  
    drawBMP("/splash240.bmp", 0, 0);
  }

  init_FPGAcomm();
  spi_xc_setcmd(XCMD_BUS_TO_ESP32);
  fpgaDate = spi_read32(F_DATEREG);
  spi_xc_setcmd(XCMD_BUS_TO_MCU);
  while (Wire.available()) Wire.read(); // Empfangene Daten verwerfen
  spi_xc_flush_rxbuf();

  #ifdef USE_WIFI
    setenv("TZ", MY_TIMEZONE, 1); // Zeitzone/Sommerzeit auch ohne WLAN-Verbindung für localtime()
    tzset();
    switch (settings.wifiMode) {
      case 1:
        wifi_connect_sta(false); // Station Mode, scan for strongest WLAN
        break;
      case 2:
        wifi_connect_ap(); // Fallback auf Access Point, wenn ungültiger Modus eingestellt ist
        break;
    }
    if (settings.wifiMode > 0) init_server();
  #endif

  initMainMenuItems();
  drawCenterMsg("Welcome to HX3", "Sound Engine", DB_INFO);
  delay(MSG_DISPLAY_TIME);

  displayMainPage(); // Initiales Zeichnen des Submenüs, so vorhanden
  requestSema.reloadOrgan = true;
}

void loop() {

  // Upload zur SPI-Flash des HX3 hat Vorrang: solange er läuft, keine SPI-/HX3-Zugriffe, keine Bedienung, 
  // kein Bildschirmschoner. Nur die Fortschrittsanzeige wird gezeichnet. Anforderungen (requestSema) bleiben
  // anstehen und werden nach dem Upload abgearbeitet.
  if (dfUploadInProgress()) {
    if (twiDrawCount > 0) {
      endScreensaver();
      if (screensaverEndRequest) screenSaverDispatch(); // Bildschirmschoner beenden, bevor die Meldung gezeichnet wird
    }
    handleDrawRequest();
    delay(2);
    return;
  }

  if (bootloaderFlags.active) {
    endScreensaver(); // Bootloader aktiv, Bildschirmschoner beenden
    requestSema.reloadOrgan = false; // Flag zurücksetzen, damit die Orgel nicht in jeder Schleife neu gezeichnet wird
    requestSema.reloadExtended = false; // Flag zurücksetzen, damit die erweiterte Anzeige nicht in jeder Schleife neu gezeichnet wird
    requestSema.reconnect = false; // Flag zurücksetzen, damit die Verbindung nicht in jeder Schleife neu aufgebaut wird
  } else do {
    uint8_t new_status = spi_xc_getstatus();
    if ((new_status != 0) && (new_status != 0xFF)) { 
      // Prüfe, ob Daten vorhanden sind und ob es sich um eine echte Nachricht vom FPGA handelt
      // Bits 7..6 sind dann "10"
      spi_xc_interpret_data();
    } else {
      break;
    }
  } while(0);
 
  checkSerialCommand();
  encoder.checkEncoder(currentMenuEntry.menuValueMax / 16);

  // Set response status for TWI request

  if ((requestSema.bootloaderMenu >= BLMENU_START) && (requestSema.bootloaderMenu <= BLMENU_EXIT)) {
    endScreensaver(); //Bildschirmschoner beenden
    if (requestSema.bootloaderMenu == BLMENU_EXIT) {
      requestSema.bootloaderExit = bootloaderFlags.active; // wird nur gesetzt, wenn der Bootloader aktiv ist
    } else {
      // enter bootloader on other web page buttons
      if (!bootloaderFlags.active) {
        drawCenterMsg("Please wait", "Rebooting", DB_INFO);
        // in blmenuToBootloaderCmd wird der entsprechende Bootloader-Befehl für das Menü-Item nachgeschlagen
        spi_xc_binarycmd(8300, blmenuToBootloaderCmd[requestSema.bootloaderMenu], 150); // Reset to Bootloader Menu an HX3 senden
        delay(2000); // wait for reboot and BL active
        requestSema.bootloaderEnter = true;
      }
    }
    BtnMenuStatus = requestSema.bootloaderMenu | (1 << 4); // Tastendruck simulieren
    delay(100); // Kurze Verzögerung, um den Bootloader-Request beim Master zu verarbeiten
    BtnMenuStatus = requestSema.bootloaderMenu; // ohne Button-Bit
    requestSema.bootloaderMenu = 0; // Flag zurücksetzen, damit der Bootloader-Request nicht erneut verarbeitet wird
  } else if (activeMenuItem < MENU_BLSTART) {
    // Index not in bootloader menu
    BtnMenuStatus = BLMENU_NONE; 
    encoder.checkButtonsAutorepeat(500, 100, SAVE_TIMEOUT);
    bootloaderFlags.active = false;
    bootloaderFlags.wasActive = false;
    requestSema.bootloaderMenu = 0; // Flag zurücksetzen
  } else {
    // Index in bootloader menu, top entry = BLMENU_START
    BtnMenuStatus = (activeMenuItem - MENU_BLSTART + BLMENU_START) | (encoder.checkButtons() << 4);
  }
  // Vom Webserver angeforderte Aktionen ausführen, z.B. Neuzeichnen der Orgelgrafik oder Neustart des ESP32
  // Diese zeichnen auf dem Display und beenden daher einen aktiven Bildschirmschoner
  if (requestSema.redrawOrgan || requestSema.reloadOrgan || requestSema.reloadExtended || requestSema.reconnect) {
    endScreensaver();
  }


  // Verbindungsverlust im STA-Modus
  if (settings.wifiMode == 1) {
    // wifiLastConnected ist der Verbindungsstatus beim letzten Durchlauf
    static uint32_t wifiLostAt = 0;
    bool wifiUp = (WiFi.status() == WL_CONNECTED) && (WiFi.localIP() != IPAddress(0,0,0,0));
    if (wifiUp != wifiLastConnected) {
      if (wifiUp) {
        if (wifiLostAt) { // nicht beim ersten Verbinden nach dem Start
          Serial.printf("MAIN: WLAN reconnected after %lu ms\r\n", (unsigned long)(millis() - wifiLostAt));
        }
        wifiLostAt = 0;
      } else if (wifiLastConnected) {
        Serial.println(F("MAIN: WLAN lost, auto-reconnect"));
        wifiLostAt = millis();
        requestSema.reconnect = true;
        if (wifiLostAt == 0) wifiLostAt = 1; // 0 bedeutet "nicht verloren"
      }
    }
  }
  
  if (requestSema.redrawOrgan) {
    redrawOrgan();
    requestSema.redrawOrgan = false; // Flag zurücksetzen, damit die Orgel nicht in jeder Schleife neu gezeichnet wird
  }

  if (requestSema.reloadOrgan) {
    spi_xc_requestEditArray(250);
    redrawOrgan();
    requestSema.reloadOrgan = false; // Flag zurücksetzen, damit die Orgel nicht in jeder Schleife neu gezeichnet wird
  }

  if (requestSema.reloadExtended) {
    spi_xc_getExtendedArray(250);
    redrawOrgan();
    requestSema.reloadExtended = false; // Flag zurücksetzen, damit die erweiterte Anzeige nicht in jeder Schleife neu gezeichnet wird
  }

  if (requestSema.showStatus) {
    if (bootloaderFlags.active) drawBLstatusBox();
    requestSema.showStatus = false; // Flag zurücksetzen, damit die erweiterte Anzeige nicht in jeder Schleife neu gezeichnet wird
  }

  // Vom I2C-Task angeforderte Bootloader-Wechsel und Meldungen hier im Hauptloop ausführen, 
  // da das TFT nur von loop() aus beschrieben werden darf (twi_onReceive läuft in eigenem Task)
  if (twiDrawCount > 0 || requestSema.bootloaderEnter || requestSema.bootloaderExit) {
    endScreensaver();
    if (screensaverEndRequest) screenSaverDispatch(); // Bildschirmschoner zuerst beenden, damit er die Meldung nicht überzeichnet
  }

  if (bootloaderFlags.active != bootloaderFlags.wasActive) {
    // Handle bootloader active state change if needed, in case we missed the transition
    if (bootloaderFlags.active) {
      // Bootloader just became active, not handled yet
      requestSema.bootloaderEnter = true; // sets active and wasActive flags
    } else {
      // Bootloader just became inactive, not handled yet
      requestSema.bootloaderExit = true; // sets active and wasActive flags
    }
    bootloaderFlags.wasActive = bootloaderFlags.active;
  }

  if (requestSema.bootloaderEnter) {
    endScreensaver(); //Bildschirmschoner beenden
    requestSema.bootloaderEnter = false;
    setupBootloaderStart();
  }

  if (requestSema.bootloaderExit) {
    endScreensaver(); //Bildschirmschoner beenden
    requestSema.bootloaderExit = false;
    setupBootloaderEnd(); // sets active and wasActive flags
  }

  if (requestSema.reset) {
    DPRINTLNF("MAIN: reset req");
    spi_xc_binarycmd(9999, 1); // Reset-Befehl
    delay(1000); // Kurze Verzögerung, damit die Antwort an den Browser gesendet werden kann, bevor der ESP32 neu startet
    ESP.restart();
  }

  if (requestSema.reconnect) {
    refreshMainPage(true); // dimmed
    switch (settings.wifiMode) {
    case 1:
      wifi_connect_sta(false); // Station Mode
      break;
    case 2:
      wifi_connect_ap(); // Fallback auf Access Point, wenn ungültiger Modus eingestellt ist
      break;
    } 
    if (settings.wifiMode > 0) init_server();
    requestSema.fullRedraw = true;
    requestSema.reconnect = false; // Flag zurücksetzen, damit die Orgel nicht in jeder Schleife neu gezeichnet wird
  }

  if (fullRedrawTimeoutActive && (millis() > fullRedrawTimeoutEndTime)) {
    requestSema.fullRedraw = true;
    fullRedrawTimeoutActive = false; 
  }

  if (requestSema.fullRedraw) {
    DPRINTLNF("MAIN: fullRedraw req");
    endScreensaver(); // Kommando vom Bootloader/Master kann das Display ändern
    refreshMainPageAndBackground();
    requestSema.fullRedraw = false;
  }

  if (refreshTimeoutActive && (millis() > refreshTimeoutEndTime)) {
    requestSema.backToMenu = true;
    refreshTimeoutActive = false; 
  }

  if (requestSema.backToMenu) {
    DPRINTLNF("MAIN: backToMenu req");
    endScreensaver(); // Kommando vom Bootloader/Master kann das Display ändern
    refreshMainPage(false); // not dimmed
    requestSema.backToMenu = false;
  }

  static uint32_t lastUpdateTime = 0;
  uint32_t currentTime = millis();
  if (currentTime - lastUpdateTime > 30) {
    lastUpdateTime = currentTime;
    sendPanelLEDs();
  }
  
  handleDrawRequest();
  // Bildschirmschoner beenden, weiterführen oder nach screensaverTimeout ohne Bedienung starten
  screenSaverDispatch();
}

