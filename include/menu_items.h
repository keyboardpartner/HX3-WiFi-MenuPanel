/*
// #############################################################################
//       __ ________  _____  ____  ___   ___  ___
//      / //_/ __/\ \/ / _ )/ __ \/ _ | / _ \/ _ \
//     / ,< / _/   \  / _  / /_/ / __ |/ , _/ // /
//    /_/|_/___/_  /_/____/\____/_/_|_/_/|_/____/
//      / _ \/ _ | / _ \/_  __/ |/ / __/ _ \
//     / ___/ __ |/ , _/ / / /    / _// , _/
//    /_/  /_/ |_/_/|_| /_/ /_/|_/___/_/|_|
//
// #############################################################################
*/

// Menu system, split into parts (all included below, in this order):
//   menu_table.h        menu structure table (from Excel sheet), forward declarations of actions
//   menu_items.h        menu navigation, main page drawing, value changes (this file)
//   menu_bootloader.h   bootloader menu setup and bootloader commands
//   menu_actions.h      save actions for presets/voices/settings, board info
//   menu_screensaver.h  screen saver control

#ifndef Menu_Items_h
#define Menu_Items_h

#include <Arduino.h>
#include "global_vars.h"
#include "Free_Fonts.h"
#include <Ticker.h>
#include "drawing.h"
#include "server.h"
#ifdef ENABLE_SCREENSAVER
#include "screensaver.h"
#endif

#include "menu_table.h"

// ------------------------------------------------------------------------------

uint16_t manualSelects[MAIN_MENU_END + 1] = {0, 0, 1, 2, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 2, 2, 0, 0, 0, 0};
const String Msg[] = {"FCK TRMP", "FCK AFD"};

// ------------------------------------------------------------------------------

void getMenuEntry(menuEntryType* entry, uint16_t index) {
  // einen Menüpunkt aus PROGMEM lesen und lokal in currentMenuEntry speichern, 
  // damit wir die Werte daraus verwenden können
  if (index >= MENU_ITEMCOUNT) return;
  memcpy_P(entry, &MenuItems[index], sizeof(menuEntryType));
}

void getActiveItem() {
  if (currentMenuState == s_inmainmenu) {
    activeMenuItem = mainMenuItem; // Aktuell ausgewähltes Menü-Item speichern, bevor es geändert wird
  } else if (currentMenuState == s_insubmenu) {
    activeMenuItem = mainMenuItems[mainMenuItem].submenuStart + subMenuProperties[mainMenuItem].itemIndex; // Aktuell ausgewähltes Menü-Item speichern, bevor es geändert wird
  }
  getMenuEntry(&currentMenuEntry, activeMenuItem); // Aktuelle Menü-Entry-Daten in globalen Variablen aktualisieren
}

void getSubMenuItemIfAssigned() {
  // Hilfsfunktion, um bei einem Menüpunkt mit zugeordnetem Untermenü direkt ins Untermenü zu wechseln, z.B. nach einem Button-Click
  if (currentMenuEntry.submenuStart >= 0) {
    currentMenuState = s_insubmenu; // Ins Untermenü wechseln, wenn im Hauptmenü
  } else {
    currentMenuState = s_inmainmenu;
  }
  getActiveItem(); // Aktuelle Menü-Entry-Daten in globalen Variablen aktualisieren
}

// ------------------------------------------------------------------------------

void initMainMenuItems() {
  // Hauptmenu aus PROGMEM lesen und lokal in tempMenuArr speichern, 
  // damit wir die Werte daraus verwenden können
  menuEntryType tempMenuEntry;
  memset(subMenuProperties, 0, sizeof(subMenuProperties)); // Submenü-Positionen auf 0 setzen
  for (uint16_t idx = 0; idx <= MAIN_MENU_END; idx++) {
    getMenuEntry(&tempMenuEntry, idx);
    // copy complete temp entry to mainMenuItems array for display and editing
    memcpy(&mainMenuItems[idx], &tempMenuEntry, sizeof(menuEntryType));
    if (tempMenuEntry.submenuStart >= 0 && tempMenuEntry.submenuEnd >= 0) {
      subMenuProperties[idx].startIndex = tempMenuEntry.submenuStart; // Startindex des Submenüs speichern
      subMenuProperties[idx].itemCount =  (tempMenuEntry.submenuEnd - tempMenuEntry.submenuStart + 1); // Anzahl der Submenüeinträge für dieses Hauptmenü berechnen und speichern
    }
  }
}

void getSubMenuItems(uint16_t main_idx) {
  // Untermenü zu Hauptmenu-Eintrag main_idx aus PROGMEM lesen und lokal in subMenuArr speichern, 
  // damit wir die Werte daraus verwenden können
  menuEntryType tempMenuEntry;
  getMenuEntry(&tempMenuEntry, main_idx);
  memset(subMenuItems, 0, sizeof(subMenuItems)); // Clear the subMenuItems array
  int16_t item_count = subMenuProperties[main_idx].itemCount; // Anzahl der Submenüeinträge für dieses Hauptmenü
  if (item_count > 0) {
    for (uint16_t idx = 0; idx < item_count; idx++) {
      getMenuEntry(&tempMenuEntry, subMenuProperties[main_idx].startIndex + idx);
      memcpy(&subMenuItems[idx], &tempMenuEntry, sizeof(menuEntryType)); // copy menu header to subMenuItems array for display
    }
  }
}


// #############################################################################
//
//     #     # ####### #     # #     #    #     #    #    #        #####  
//     ##   ## #       ##    # #     #    #     #   # #   #       #     # 
//     # # # # #       # #   # #     #    #     #  #   #  #       #       
//     #  #  # #####   #  #  # #     #    #     # #     # #        #####  
//     #     # #       #   # # #     #     #   #  ####### #             # 
//     #     # #       #    ## #     #      # #   #     # #       #     # 
//     #     # ####### #     #  #####        #    #     # #######  #####  
//                                                                
// #############################################################################

// -----------------------------------------------------------------------------

void selectSubMenu(int16_t delta) {
  // Hilfsfunktion, um einen Untermenüpunkt auszuwählen, z.B. nach einem UP/DOWN-Click
  drawSubmenuSelect(mainMenuItem, delta); // Submenü-Auswahl aktualisieren
  activeMenuItem = mainMenuItems[mainMenuItem].submenuStart + subMenuProperties[mainMenuItem].itemIndex;
  getMenuEntry(&currentMenuEntry, activeMenuItem); // Aktuelle Menü-Entry-Daten in globalen Variablen aktualisieren
}

// -----------------------------------------------------------------------------

void redrawOrgan() {
  if (currentMenuEntry.displayType == tm_preset) {
    drawMainOrgan();
    drawOrgan(ORGANBOX_LEFT, ORGANBOX_TOP,  1); // Zeichnet die Orgelgrafik, z.B. für die Anzeige der Registerbelegung oder ähnliches
  } else {
    drawSubmenuSelect(mainMenuItem, 0); // Submenü-Auswahl aktualisieren
    drawOrgan(ORGANBOX_LEFT, ORGANBOX_TOP, manualSelects[mainMenuItem]); // Zeichnet die Orgelgrafik, z.B. für die Anzeige der Registerbelegung oder ähnliches
  }
  drawValue(&currentMenuEntry); // Zeichnet die Anzeige für den aktuellen Wert des Menüeintrags
}

void refreshMainPage(bool dimmed = false) {
  refreshTimeoutActive = false; // Flag zurücksetzen
  setMainDimmedState(dimmed); // Hauptfenster wieder auf normale Helligkeit setzen
  drawMainMenu(mainMenuItem);
  if (bootloaderFlags.active ) {
    drawBLstatusBox();
  } else {
    redrawOrgan(); 
  }
}

void refreshMainPageAndBackground() {
  if (DISPLAY_H == 142) {
    drawBMP("/background142.bmp", 0, 0);
  // } else if (DISPLAY_H == 170) {
  //   drawBMP("/background170.bmp", 0, 0);
  } else {  
    drawBMP("/background240.bmp", 0, 0);
  }
  refreshMainPage(false);
}

void displayMainPage() {
  // nach Message oder beim Start aufzurufen
  fullRedrawTimeoutActive = false; // Flag zurücksetzen
  setMainDimmedState(false);
  currentMenuState = s_inmainmenu; // Zurück zum Hauptmenü, um die Anzeige zu aktualisieren
  if (DISPLAY_H == 142) {
    drawBMP("/background142.bmp", 0, 0);
  // } else if (DISPLAY_H == 170) {
  //   drawBMP("/background170.bmp", 0, 0);
  } else {  
    drawBMP("/background240.bmp", 0, 0);
  }
  activeMenuItem = mainMenuItem; // Aktuell ausgewähltes Menü-Item speichern, bevor es geändert wird
  getMenuEntry(&currentMenuEntry, activeMenuItem); // Aktuelle Menü-Entry-Daten in globalen Variablen aktualisieren
  getSubMenuItems(mainMenuItem); // Submenü-Strings basierend auf der Auswahl im Hauptmenü aktualisieren
  refreshMainPage(false);
}

// -----------------------------------------------------------------------------

void sendPanelLEDs() {
  // Sende PER und VIB an das 74HC595-Schieberegister, um die LEDs am Panel zu steuern
  // PERC ON: Bit 7, PERC SOFT: Bit 6, PERC FAST: Bit 5, PERC THIRD: Bit 4, 
  // VIB ON UPPER: Bit 3, VIB ON LOWER: Bit 2, Rotary: Bit 1, Bit 0 unbenutzt
  uint8_t led_state = 0;
  if (hx3EditArray[128] != 0) {
    led_state |= 0b10000000; // Bit 7 für PERC ON
  }
  if (hx3EditArray[129] != 0) {
    led_state |= 0b01000000; // Bit 6 für PERC SOFT
  }
  if (hx3EditArray[130] != 0) {
    led_state |= 0b00100000; // Bit 5 für PERC FAST
  }
  if (hx3EditArray[131] != 0) {
    led_state |= 0b00010000; // Bit 4 für PERC THIRD
  }
  if (hx3EditArray[132] != 0) {
    led_state |= 0b00001000; // Bit 3 für VIB ON UPPER
  }
  if (hx3EditArray[133] != 0) {
    led_state |= 0b00000100; // Bit 2 für VIB ON LOWER
  }
  spi_sendLEDs(led_state);
}

// #############################################################################

// Change the value of a menu entry based on the delta from the rotary encoder and call the editAction if defined
void changeValue(menuEntryType *entry, int16_t delta) {
  if (entry->editArrayIdx >= 0) {
    int16_t newValue = delta + hx3EditArray[entry->editArrayIdx];
    if (newValue < entry->menuValueMin) newValue = entry->menuValueMin;
    if (newValue > entry->menuValueMax) newValue = entry->menuValueMax;
    hx3EditArray[entry->editArrayIdx] = newValue; // Beispiel: Rückgabe eines Werts aus einem Array
    editArrayRev = editArrayRev + 1; // Webseiten per Polling informieren, dass sich ein Wert geändert hat
    // Bei Presets, Voices, Orgel- und Speaker-Modellen Array neu anfordern,
    // damit die Anzeige aktualisiert wird
    switch (entry->editArrayIdx) {
      case 256: // Rotary Slow/Stop/Fast
        spi_xc_binarycmd(entry->editArrayIdx + 1000, newValue, 50);
        if (newValue == 0) {
          spi_xc_binarycmd(1134, 1); // RUN/STOP Bit
          spi_xc_binarycmd(1135, 0); // Slow/Fast-Bit
        } else if (newValue == 1) {
          spi_xc_binarycmd(1134, 0); // RUN/STOP Bit
          spi_xc_binarycmd(1135, 0); // Slow/Fast-Bit
        } else if (newValue == 2) {
          spi_xc_binarycmd(1134, 1); // RUN/STOP Bit
          spi_xc_binarycmd(1135, 1); // Slow/Fast-Bit
        }
        break;
      case 268: // Preset/Voice changes
      case 269: // Voice-Nummer Upper
      case 270: // Voice-Nummer Lower
      case 271: // Voice-Nummer Pedal
      case 265: // Orgelmodell
      case 266: // Speakermodell
        spi_xc_binarycmd(entry->editArrayIdx + 1000, newValue, 250);
        break;
      default: // Standard-Aktion: Wert an HX3 senden
        spi_xc_binarycmd(entry->editArrayIdx + 1000, newValue, 50);
        break;
    }
  }
}

#include "menu_bootloader.h"
#include "menu_actions.h"
#include "menu_screensaver.h"

#endif
