#ifndef TWI_MSG_H
#define TWI_MSG_H

// #############################################################################
//
//     ####### #     # ###       #     #  #####   #####
//        #    #  #  #  #        ##   ## #     # #     #
//        #    #  #  #  #        # # # # #       #
//        #    #  #  #  #        #  #  #  #####  #  ####
//        #    #  #  #  #        #     #       # #     #
//        #    #  #  #  #        #     # #     # #     #
//        #     ## ##  ###       #     #  #####   #####
//
// #############################################################################

// TWI/I2C muss benutzt werden, wenn FPGA nicht bereit ist, z.B. im Bootloader.
// Hier als Ersatz für altes 16x2-Display

#include <Arduino.h>
#include "global_vars.h"
#include "spi_xchange.h"
#include "parser.h"
#include "menu_items.h"
#include "drawing.h"

// #############################################################################

// Nicht benutzt wegen Fehler im I2C-Handling seitens STM32

// void twi_paramVal2buf(uint16_t param, uint16_t value) {
//   memset(esp32twi.txBuffer, 0, sizeof(esp32twi.txBuffer)); // Empfangspuffer vor der Verwendung löschen, um alte Daten zu entfernen
//   esp32twi.txBuffer[1] = (uint8_t)(param & 0xFF); // Parameter-Nummer als Low-Byte senden
//   esp32twi.txBuffer[2] = (uint8_t)((param >> 8) & 0xFF); // Parameter-Nummer als High-Byte senden
//   esp32twi.txBuffer[3] = (uint8_t)(value & 0xFF); // Wert als Low-Byte senden
//   esp32twi.txBuffer[4] = (uint8_t)((value >> 8) & 0xFF); // Wert als High-Byte senden
//   esp32twi.txLen = 5; // Länge der zu sendenden Daten (Status + Parameter + Wert)
// }

// void twi_sendResponse(uint16_t param, uint16_t value) {
//   twi_paramVal2buf(param, value);
//   esp32twi.txStatus = TWI_BINARY_RESP;
// }

// void twi_sendCmd(uint16_t param, uint16_t value) {
//   twi_paramVal2buf(param, value);
//   esp32twi.txStatus = TWI_BINARY_CMD;
// }

// void twi_sendRequest(uint16_t param) {
//   memset(esp32twi.txBuffer, 0, sizeof(esp32twi.txBuffer)); // Empfangspuffer vor der Verwendung löschen, um alte Daten zu entfernen
//   esp32twi.txStatus = TWI_BINARY_REQ;
//   esp32twi.txBuffer[1] = (uint8_t)(param & 0xFF); // Parameter-Nummer als Low-Byte senden
//   esp32twi.txBuffer[2] = (uint8_t)((param >> 8) & 0xFF); // Parameter-Nummer als High-Byte senden
//   esp32twi.txLen = 3; // Länge der zu sendenden Daten (Status + Parameter)
// }

// #############################################################################

// Zeichenanforderungen legen queueDraw()/queueSmallMessage() in der FIFO twiDrawQueue (global_vars.h) ab.
// Der Hauptloop zeichnet sie nacheinander mit handleDrawRequest() (drawing.h).

// Frame vom Master in esp32twi.rxBuffer: Byte 0 = Kommando, Byte 1 = Anzahl der folgenden Nutzdaten-Bytes (0 = keine), danach die Nutzdaten.
// payloadLen ist die Länge laut Längenbyte (bereits auf Vollständigkeit geprüft).
// Läuft im I2C-Task: hier darf NICHT gezeichnet und nicht auf SPI zugegriffen werden, nur Daten/Flags setzen.
// Anzeigen werden mit queueDraw() vorgemerkt und in loop() von handleDrawRequest() gezeichnet.
void twi_interpret_rxdata()
{
  const uint8_t cmd = esp32twi.rxBuffer[0];
  uint8_t payloadLen = esp32twi.rxBuffer[1];
  const uint8_t *payload = &esp32twi.rxBuffer[2]; // erstes Nutzdaten-Byte
  // Timeout oder Zahl aus den ersten beiden Nutzdaten-Bytes zusammensetzen
  uint16_t payload_number = (payloadLen >= 2) ? ((payload[1] << 8) | payload[0]) : 0;

  switch (cmd)
  {                             // Je nach Kommandobyte unterschiedliche Aktionen ausführen
  case TWI_ESPCMD_DRAW_PROGBARBOX:  // Bootloader-Progress-Bar
  case TWI_ESPCMD_DRAW_BLOCKNUMBOX: // mit Zahl
  case TWI_ESPCMD_DRAW_VALUEBOX:   // in Value-Box rechts oben anzeigen
  case TWI_ESPCMD_DRAW_INFOMSG: // String-Info-Message vom I2C-Master empfangen, um eine Nachricht auf dem Display anzuzeigen
  case TWI_ESPCMD_DRAW_REQMSG:  // String-Request-Message
  case TWI_ESPCMD_DRAW_ERRMSG:  // String-Error-Message
  {
    if (payloadLen < 2)
      return; // Wenn nicht mindestens der Timeout-Wert empfangen wurde, abbrechen
    // Strings aus den Nutzdaten extrahieren, ab Byte 2 bis 0-Terminator oder Linefeed #10, je nachdem, was zuerst kommt
    char line1[sizeof(TwiDrawRequest::line1)] = {0};
    char line2[sizeof(TwiDrawRequest::line2)] = {0};
    uint16_t twi_idx, n1 = 0, n2 = 0;
    // die ersten zwei Nutzdaten-Bytes enthalten Timeout-Wert in ms
    for (twi_idx = 2; twi_idx < payloadLen; twi_idx++)
    {
      if (payload[twi_idx] == 0 || payload[twi_idx] == 10)
      { // 0-Terminator oder Linefeed als Ende der Nachricht
        break;
      }
      if (n1 < sizeof(line1) - 1)
        line1[n1++] = (char)payload[twi_idx]; // Zeichen zur ersten Zeile hinzufügen
    }
    if (twi_idx < payloadLen && payload[twi_idx] == 10)
    { // Wenn Linefeed gefunden wurde, könnte eine zweite Zeile folgen
      for (uint16_t j = twi_idx + 1; j < payloadLen; j++)
      {
        if (payload[j] == 0 || payload[j] == 10)
        { // 0-Terminator oder weiteres Linefeed als Ende der zweiten Nachricht
          break;
        }
        if (n2 < sizeof(line2) - 1)
          line2[n2++] = (char)payload[j]; // Zeichen zur zweiten Zeile hinzufügen
      }
    }
    queueDraw(cmd, payload_number, line1, line2);
    break;
  }

  case TWI_ESPCMD_DRAW_FWRECOVER:
  case TWI_ESPCMD_DRAW_FPGARECOVER:
  case TWI_ESPCMD_DRAW_SDLOAD:
  case TWI_ESPCMD_DRAW_SDERR:
  case TWI_ESPCMD_DRAW_UNPACK:
  case TWI_ESPCMD_DRAW_WIFI_RCVD:
  case TWI_ESPCMD_DRAW_DFU:
  case TWI_ESPCMD_DRAW_DFU_RCVD:
  case TWI_ESPCMD_DRAW_DONE:
  case TWI_ESPCMD_BLERR_FPGA:
  case TWI_ESPCMD_BLERR_FW:
  case TWI_ESPCMD_DRAW_WAIT:
    queueDraw(cmd, payload_number);
    break;

  case TWI_ESPCMD_BLSTART:
    cancelDraw();                 // Bootloader-Start baut die Anzeige komplett neu auf
    bootloaderFlags.busy = false; // Bedienungs-Flag zurücksetzen, da der Bootloader nicht mehr aktiv ist
    requestSema.bootloaderMenu = BLMENU_START;
    break;
  case TWI_ESPCMD_BLEXIT:              // Message abschalten, Main Window anzeigen
    cancelDraw();                      // Bootloader-Start baut die Anzeige komplett neu auf
    bootloaderFlags.busy = false;      // Bedienungs-Flag zurücksetzen, da der Bootloader nicht mehr aktiv ist
    requestSema.bootloaderMenu = BLMENU_EXIT; // Setze das Bootloader-Menü auf EXIT
    break;

  case TWI_ESPCMD_RESET: // Wenn erstes Byte 0x5F ist, fordere einen Neustart des ESP32 an
    bootloaderFlags.active = false;
    bootloaderFlags.wasActive = false;
    bootloaderFlags.busy = false; // Flag zurücksetzen, da der Bootloader nicht mehr aktiv ist
    requestSema.reset = true;     // Flag setzen, damit der Neustart im Hauptloop durchgeführt wird
    break;

  case TWI_ESPCMD_BOARDINFO:
    if (payloadLen < sizeof(boardInfo))
    { // Board-Info unvollständig
      DPRINTLNF("TWI: Board Info incomplete");
      return;
    }
    DPRINTLNF("TWI: Board Info rcvd");
    memcpy(&boardInfo, payload, sizeof(boardInfo)); // Board-Info aus den Nutzdaten extrahieren
    break;
  case TWI_ESPCMD_RELOAD:
    requestSema.reloadOrgan = true; // Flag setzen, um die Organ-Daten neu zu laden
    break;

  case TWI_ESPCMD_BACK_TO_MENU:
    requestSema.fullRedraw = true;
    break;

  case TWI_ESPCMD_SETSTATUS:
    if (payloadLen < 1)
      return; // Wenn nicht genügend Daten empfangen wurden, abbrechen
    bootloaderInfo.byte = payload[0];
    bootloaderFlags.busy = bootloaderInfo.bits.BL_busy;
    bootloaderFlags.active = bootloaderInfo.bits.BL_active;
    bootloaderFlags.fwOk = bootloaderInfo.bits.FW_OK;
    bootloaderFlags.fpgaOk = bootloaderInfo.bits.FPGA_OK;
    bootloaderFlags.sdPresent = bootloaderInfo.bits.SD_present;
    requestSema.showStatus = true;
    // DPRINTF("TWI: Status, FW_OK: ");
    // DPRINT(String(bootloaderFlags.fwOk));
    // DPRINTF(", FPGA_OK: ");
    // DPRINT(String(bootloaderFlags.fpgaOk));
    // DPRINTF(", SD_present: ");
    // DPRINT(String(bootloaderFlags.sdPresent));
    // DPRINTF(", BL_active: ");
    // DPRINT(String(bootloaderFlags.active));
    // DPRINTF(", BL_busy: ");
    // DPRINTLN(String(bootloaderFlags.busy));
    break;

  case TWI_ESPCMD_GETSTATUS:
    // wurde schon in twi_onReceive() behandelt, daher hier nichts tun
    break;
  default:
    DPRINTF("TWI: Unknown cmd 0x");
    DPRINTLN(String(cmd, HEX));
    break;
  }
}

// #############################################################################

// Registered Callback vom TWI-Slave nach einem Lesezugriff des Masters:
// Frame für ein Lesen ohne vorheriges Kommando bereitstellen (hier nicht benutzt, siehe unten)
// void twi_onRequest() {
//   twi_fillStatusFrame();
//   Wire.write(esp32twi.txBuffer, 1);
// }

// Callback vom TWI-Slave, wenn Daten vom Master geschrieben wurden, z.B. um eine Nachricht auf dem Display anzuzeigen oder einen Neustart anzufordern
// Der ESP32-Slave ruft den Callback erst am Ende der Master-Schreibübertragung (STOP) auf, daher sind alle Bytes des Frames bereits da.
// Frame: [Kommando][Länge N][N Nutzdaten-Bytes]; interpretiert wird nur, wenn der Frame vollständig ist.
void twi_onReceive(int len)
{
  uint16_t twi_idx = 0;
  memset(esp32twi.rxBuffer, 0, sizeof(esp32twi.rxBuffer)); // Empfangspuffer vor der Verwendung löschen, um alte Daten zu entfernen
  if (len > 0)
  {
    while (Wire.available())
    {
      esp32twi.rxBuffer[twi_idx++] = Wire.read(); // Empfangene Daten im Buffer speichern, um sie später zu verarbeiten
      if (twi_idx >= sizeof(esp32twi.rxBuffer))
      {
        DPRINTLNF("TWI: Rx Buffer overflow");
        while (Wire.available())
          Wire.read(); // Rest verwerfen
        return;        // Frame unvollständig, nicht interpretieren
      }
    }
    if (esp32twi.rxBuffer[0] == TWI_ESPCMD_GETSTATUS)
    {
      // Der ESP32-I2C-Slave kann nicht "on the fly" antworten: Der TX-FIFO muss VOR dem Lesen durch den Master gefüllt sein.
      // Der Request-Callback wird erst nach Ende des Master-Lesezugriffs (STOP) aufgerufen. Daten, die dort geschrieben werden,
      // kommen erst beim NÄCHSTEN Lesen beim Master an. Daher wird die Antwort auf GETSTATUS schon in twi_onReceive() geladen.
      // Master-Ablauf: Kommando TWI_ESPCMD_GETSTATUS schreiben, STOP, 1 ms warten,
      // dann 1 Byte lesen (kein Repeated Start!). Nur EIN Byte, mehrere funktioniert nicht mit STM32 als Master

      // Why not Wire.write() here: with onRequest() unregistered,
      // the byte would sit in the library's txBuffer and never be sent.
      // The master would read filler, and the buffer would fill up with unsent bytes,
      // because txLength is only reset inside onRequestService().
      // So Wire.write() only works inside a registered onRequest callback. As discussed earlier,
      // on the classic ESP32 that callback runs after the master's read has finished,
      // so its data arrives one read late.

      // What Wire.slaveWrite() does: it is the call that onRequestService() makes underneath.
      // It writes straight into the hardware TX FIFO, so the byte is ready before the master reads.
      // It works from any context, including twi_onReceive(), and that is why GETSTATUS
      // can answer on the very next read.
      Wire.slaveWrite(&BtnMenuStatus, 1);
    }
    else
    {
      if (twi_idx < 2 || twi_idx < 2u + esp32twi.rxBuffer[1])
      {
        DPRINTF("TWI: Incomplete frame, Cmd 0x");
        DPRINTLN(String(esp32twi.rxBuffer[0], HEX));
      }
      else
      {
        twi_interpret_rxdata();
      }
    }
  }
}

#endif