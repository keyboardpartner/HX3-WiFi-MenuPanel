#ifndef PARSER_H
#define PARSER_H

// just for remotely testing some functions, may be removed later

#include <Arduino.h>
#include <ctype.h>
#include "global_vars.h"
#include "fpga_config.h"
#include "spi_xchange.h"
#include "twi_msg.h"
#include "dataflash.h"

// -----------------------------------------------------------------------------
// Parser: Wert holen
// -----------------------------------------------------------------------------

void parseGetValue(uint16_t index) {
  // Hier können die Werte für die GET-Kommandos zurückgegeben werden, z.B. über Serial.print()
  if (index <= 3) {
    uint32_t spi_result = spi_read32(index);
    Serial.print(spi_result);
    Serial.print(" [");
    Serial.print(spi_result, HEX);
    Serial.println("]");
  } else if (index >= 1000) {
    int16_t resp = spi_xc_binaryreq(index); // Sende Binary Request an MCU
    Serial.println(resp);
  } else {
    uint8_t new_status;
    switch (index)
    {
    case 100:
      Serial.print(F("WiFi STATUS: "));
      Serial.print(WiFi.status());
      Serial.print(" (");
      Serial.print(WiFi.RSSI());
      Serial.print(F(" dBm) IP: "));
      Serial.println(WiFi.localIP());
      break;
    case 101:
      if (WiFi.status() == WL_CONNECTED)  WiFi.disconnect(true);
      Serial.println(F("WiFi disconnected."));
      break;
    case 102:
      wifi_connect_sta(false); // without scan
      requestSema.backToMenu = true;
      break;
    case 103:
      wifi_connect_sta(true); // with scan
      requestSema.backToMenu = true; // not dimmed 
      break;
    case 104:
      wifi_connect_ap();
      requestSema.backToMenu = true; // not dimmed 
      break;
    case 247:
      new_status = spi_xc_getstatus();
      spi_print_status(new_status);
      break;
    case 400:
      showDirectory();
      break;
#ifdef DEBUG_SPI_TESTS
    case 500:
      spi_xc_requestEditArray();
      break;
    case 501:
      spi_xc_getExtendedArray();
      break;
    // case 520:
    //   spi_xc_fifotest();
    //   break;
    case 555:
      spi_xc_sendstringcmd("1001=55", 100);
      break;
    case 600:
    case 601:
    case 602:
    case 603:
    case 604:
    case 605:
    case 606:
    case 607:
      index -= 600;
      spi_dump_xchgbuf(index * 256, 256);
      break;
    case 608:
      spi_dump_buf(hx3EditArray, 0, 64);
      break;
    case 609:
      spi_dump_buf(hx3ExtendedArray, 0, 64);
      break;
#endif
    case 610:
      DPRINTLNF("Activate QSPI for ESP");
      spi_xc_qspi_activate();
      break;
    case 611:
      DPRINTLNF("Cancel QSPI, reboot DSP");
      spi_xc_qspi_deactivate();
      DPRINTLNF("Done.");
      break;
    case 612:
      df_getChipParams();
      break;
    case 613:
      df_reset();
      break;
    case 700:
      spi_xc_sendstringcmd("1000=85");
      break;
    case 701:
      spi_xc_sendstringcmd("1000?");
      break;
    case 710:
      DPRINTLNF("Force QSPI for ESP");
      spi_xc_setcmd(XCMD_BUS_TO_ESP32);
      spi_xc_setcmd(XCMD_ENABLE_QSPI);
      break;
    case 711:
      DPRINTLNF("Bus to MCU, disable QSPI for ESP");
      spi_xc_setcmd(XCMD_BUS_TO_MCU);
      DPRINTLNF("Done.");
      break;

    case 800: // print all bootloaderFlags
      Serial.printf("bootloaderFlags.active: %d\n", bootloaderFlags.active);
      Serial.printf("bootloaderFlags.wasActive: %d\n", bootloaderFlags.wasActive);
      Serial.printf("bootloaderFlags.busy: %d\n", bootloaderFlags.busy);
      Serial.printf("bootloaderFlags.fwOk: %d\n", bootloaderFlags.fwOk);
      Serial.printf("bootloaderFlags.fpgaOk: %d\n", bootloaderFlags.fpgaOk);
      Serial.printf("bootloaderFlags.sdPresent: %d\n", bootloaderFlags.sdPresent);
      break;
    case 998:
      ESP.restart();
      break;
    case 999:
      requestSema.reset = true;
      break;

    default:
      Serial.print("Invalid index: ");
      Serial.println(index);
      break;
    }
  }
}

// -----------------------------------------------------------------------------
// Parser: Wert setzen
// -----------------------------------------------------------------------------

void parseSetValue(uint16_t index, uint32_t value)
{
  // Hier können die Werte für die SET-Kommandos gesetzt werden
  if (index <= 240)
  {
    spi_write32(index, value);
  }
  else
  {
    if (index >= 1000)
    {
      spi_xc_binarycmd(index, value); // Sende einfachen Binary Command an FPGA, siehe parser.mpas
    }
    else
    {
      switch (index)
      {
      case 400:
        spi_sendLEDs(value);
        break;
      // case 444:
      //   twi_sendCmd(1000, value); // Sende einfachen TWI-Befehl an MCU, siehe parser.mpas
      //   break;
      case 556:
        spi_dump_xchgbuf(value, 64);
        break;
      case 620:
        df_getChipParams();
        df_dump_block(value, 256);
        break;
      case 621:
        df_getChipParams();
        df_dump_block(value, 4096);
        break;
      default:
        Serial.print("/ Invalid index: ");
        Serial.println(index);
        break;
      }
    }
  }
}

typedef struct
{
  uint16_t first;          // Erster Wert, z.B. Index oder Parameter
  uint32_t second;         // Optional: Zweiter Wert, z.B. Wert zum Setzen
  bool hasSecond;
} ParseResult;

ParseResult parseCommand(const char *input)
{
  ParseResult result = {0, 0, false};
  if (input == NULL || input[0] == '\0')
  {
    return result;
  }

  int index = 0;

  // Skip leading whitespace
  while (input[index] == ' ' || input[index] == '\t')
  {
    index++;
  }

  // Parse first value (number)
  if (isdigit(input[index]))
  {
    uint16_t firstNum = 0;
    while (input[index] != '\0' && isdigit(input[index]))
    {
      firstNum = firstNum * 10 + (input[index] - '0');
      index++;
    }
    result.first = firstNum;
  }

  // Skip whitespace before delimiter
  while (input[index] == ' ' || input[index] == '\t')
  {
    index++;
  }

  // Check for delimiter '='
  if (input[index] == '=')
  {
    index++;
    result.hasSecond = true;

    // Skip whitespace after delimiter
    while (input[index] == ' ' || input[index] == '\t')
    {
      index++;
    }

    // Parse second value (number)
    if (isdigit(input[index]))
    {
      uint32_t secondNum = 0;
      while (input[index] != '\0' && isdigit(input[index]))
      {
        secondNum = secondNum * 10 + (input[index] - '0');
        index++;
      }
      result.second = secondNum;
    }
  }

  return result;
}

void checkSerialCommand()
{
  static char buffer[64] = {0};
  static int bufferIndex = 0;
  ParseResult result = {0, 0, false};

  while (Serial.available())
  {
    char c = Serial.read();
    if (c == 0x1B)
    { // Escape = Cancel Command
      bufferIndex = 0;
      buffer[0] = '\0';
      Serial.println("/ Command input cancelled");
      return;
    }

    if (c == '\n' || c == '\r')
    {
      if (bufferIndex > 0)
      {
        buffer[bufferIndex] = '\0';
        result = parseCommand(buffer);
        bufferIndex = 0;
        if (result.hasSecond)
        {
          parseSetValue(result.first, result.second);
        }
        else
        {
          parseGetValue(result.first);
        }
      }
      return;
    }
    else if (c == 127 || c == '\b')
    { // DEL or backspace
      if (bufferIndex > 0)
      {
        bufferIndex--;
        buffer[bufferIndex] = '\0';
      }
    }
    else if (bufferIndex < sizeof(buffer) - 1)
    {
      buffer[bufferIndex++] = c;
    }
  }
}

#endif // PARSER_H