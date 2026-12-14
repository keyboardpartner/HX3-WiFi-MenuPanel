#ifndef Menu_Bootloader_h
#define Menu_Bootloader_h

// Bootloader menu setup and bootloader commands.
// Included by menu_items.h

// #############################################################################
//
//        #     #####  ####### ### ####### #     # 
//       # #   #     #    #     #  #     # ##    # 
//      #   #  #          #     #  #     # # #   # 
//     #     # #          #     #  #     # #  #  # 
//     ####### #          #     #  #     # #   # # 
//     #     # #     #    #     #  #     # #    ## 
//     #     #  #####     #    ### ####### #     # 
//                                                 
// #############################################################################


// Action for special menu items that require custom handling, 
// e.g. to display the value in a specific way or to perform additional operations  when the value changes. 
// The action function takes two parameters: 
// line_color can be used to set the color of the text when displaying the value
// delta represents the change from the rotary encoder (e.g. +1 or -1) that can be used to calculate the new value.

// Setup the bootloader menu with the specified item, 
// also used by server requests to enter the bootloader menu.
// blmenu_Item represents the bootloader menu item 
// TWI_BLMENU_START..TWI_BLMENU_EXIT to activate.
void setupBootloadMenu(uint16_t blmenu_Item) {
  endScreensaver();
  mainMenuItem = MAIN_MENU_BL;
  activeMenuItem = MAIN_MENU_BL; // Setze das aktive Menü auf den Start des Bootloader-Menüs
  getMenuEntry(&currentMenuEntry, activeMenuItem); // Aktuelle Menü-Entry-Daten in globalen Variablen aktualisieren
  getSubMenuItems(mainMenuItem); // Submenü-Strings basierend auf der Auswahl im Hauptmenü aktualisieren
  activeMenuItem = mainMenuItems[mainMenuItem].submenuStart 
                 + subMenuProperties[mainMenuItem].itemIndex 
                 + blmenu_Item - BLMENU_START; // Adjust for bootloader menu start
  currentMenuState = s_insubmenu;
  bootloaderFlags.wasActive = true;
  bootloaderFlags.active = true;
  bootloaderFlags.busy = false;
  activeMenuItem = MENU_BLSTART; // Setze das aktive Menü auf den Start des Bootloader-Menüs
  setMainDimmedState(false); // Hauptfenster wieder auf normale Helligkeit setzen
  drawMainMenu(mainMenuItem);
  drawSubMenuEntries(subMenuProperties[mainMenuItem].startLine, 
    subMenuProperties[mainMenuItem].itemCount, 
    blmenu_Item - BLMENU_START);
  drawValueBox("Bootloader", "started", TFT_YELLOW);
  drawBLstatusBox(); // Display initial bootloader status with status_byte = 0
}

void setupBootloaderStart() {
  // executed in main loop context, not in ISR or server handler
  spi_xc_binarycmd(8300, 0x0A, 150); // Reset to Bootloader Menu an HX3 senden
  BtnMenuStatus = BLMENU_BUSY;
  if (DISPLAY_H == 142) {
    drawBMP("/background142.bmp", 0, 0);
  // } else if (DISPLAY_H == 170) {
  //   drawBMP("/background170.bmp", 0, 0);
  } else {  
    drawBMP("/background240.bmp", 0, 0);
  }
  setupBootloadMenu(BLMENU_START); // Initialize bootloader menu with start item
}

void setupBootloaderEnd() {
  // executed in main loop context, not in ISR or server handler
  dfUploadEnd();
  bootloaderFlags.active = false;
  bootloaderFlags.wasActive = false;
  bootloaderFlags.busy = false;
  refreshMainPage(true);
  drawBLstatusBox();
  drawCenterMsg("Bootloader done", "Exit to Firmware", DB_INFO);
  delay(1000);
  encoder.waitReleased(0);
  mainMenuItem = 0;
  activeMenuItem = 0;
  currentMenuState = s_inmainmenu; // Zurück zum Hauptmenü, um die Anzeige zu aktualisieren
  displayMainPage();
  BtnMenuStatus = BLMENU_NONE; // Setze den Status auf None nach dem Verlassen des Bootloaders
}


void enterBootloader() {
  // Enter Bootloader Menu when inactive
  requestSema.bootloaderEnter = true;
 }

void exitBootloader() {
  // Exit Bootloader Menu when active
  requestSema.bootloaderExit = true;
}

void bootloaderCmd() {
  // wird ansonsten vom TWI-Handler behandelt
  DPRINTF("bootloaderCmd called, activeMenuItem=");
  DPRINTLN(activeMenuItem);
  BtnMenuStatus = (activeMenuItem - MENU_BLSTART + BLMENU_START);
  if (activeMenuItem == MENU_BLEXIT) {
    requestSema.bootloaderExit = true;
  }
}

#endif
