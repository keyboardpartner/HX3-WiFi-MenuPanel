# HX3 WiFi MenuPanel

<img src="/pics/wifi_esp_00.jpg" width="800">

### Approach for a web- and GUI-based Menu Panel with ESP32 and color TFT display for the HX3 electronic organ (FPGA based)

Uses the [TFT_eSPI framework from Bodmer](https://github.com/Bodmer/TFT_eSPI/). Evironments for 320x240, 320x170 (ST7789) and 428x142 (NV3007) color TFTs available. TFT_eSPI does not offer a built-in driver for the newer NV3007 display. Place files from supplied in /tft_driver/NV3007_DRIVER directory in the appropriate locations in .pio/libdeps/hx3_esp32_nv3007/TFT_eSPI directory of your project when using **[env:hx3_esp32_nv3007]** Platformio environment setting.

Replaces older design with legacy 16x2 text-only LCD. Communicates through SPI with STM32 firmware with very fast data transfers and through TWI/I2C with STM32 bootloader and offers a comprehensive GUI, using the same controls (encoder knob, up/down buttons) as the old HX3 MenuPanel. It will fit in any HX3 MIDI Expander ("Plexi"); a special version with a wide, narrow TFT (NV3007) is planned for other installations. Both use the same PCB, available soon.

Due to restrictions of STM32 bootloader, communication is very basic in **Bootloader Mode** (reports menu status, menu position and encoder button press only and displays messages), while the main firmware can exchange HX3 commands or large chunks of data (array contents, update data) through a dedicated FPGA FIFO, available from FPGA version #02112026 and up.

Requires a new STM32 Bootloader (version 1.21 and up) installed on the mainboard MCU, otherwise updates are not possible. Installation of bootloader can only be done in factory or by use of an ST-Link compatible programmer.

### Development Status

**Web pages (data/)**

The HX3 WiFi MenuPanel creates web pages for basic control, editable parameter lists, and an upload page for easy firmware/FPGA updates via browser. All pages may be accessed through access point or router with any browser or mobile device.

**Index page**
 * Allows upload of firmware/FPGA/preset etc. files directly to HX3 device without use of HX3 Manager
 * Allows upload of web pages, parameter lists and style sheets to ESP32 WiFi interface
 * Allows starting the mainboard bootloader for DFU and SD card updates as known from HX3 Manager

<img src="pics/FPGA%20Uploader.png" width="480">

**Manual pages**
 * Simple user interface for basic control of upper, lower and pedal manuals
 * Preset buttons show active voice preset 0..11
 * "Save Voice" button stores active voice preset on mainboard

<img src="pics/Upper%20Manual.png" width="600">

**Parameter pages**
 * 10 Paramater lists with all editable HX3 parameters including organ and speaker setup
 * Parameter lists may contain numeric, slider, switch and bitfield controls
 * Drop-down menus and help text not supported yet

**Board Info page**
 * Displays all firmware versions and serial/licence numbers
 * Allows entering new licences to be stored on mainboard

<img src="pics/HX3%20Edit%20Board%20Params.png" width="480">

**ESP32 LittleFS files (data/)**
 * All pages use the single stylesheet `style.css` (`style.css.gz` must be regenerated after every change, the server prefers the `.gz` file). `panel.css` and `panel.html` are gone.
 * `index.html` (with logo), `params.html`, `upper.html`, `lower.html`, `pedal.html` share the "panel" look: `.panel`, `.panel-header`, `.panel-section`, `.btn`, link bar `li.panel-links` (current page bold/unlinked).
 * `upper.html`: Vibrato switches (left), upper drawbars + presets + "Save Voice" (middle), percussion, vibrato mode rotary, "Save to Preset" + number input (right). The number input shows `hx3EditArray[268]`; "Save to Preset" saves the overall preset (`/savepreset`), "Save Voice" is separate.
 * `lower.html` / `pedal.html`: same three-column grid with empty left/right sections (fixed widths 126/290 px in CSS) so drawbar spacing is identical on all three pages. Empty sections are hidden on narrow screens.
 * Pedal drawbar indices in hx3EditArray: 72 (16), 73 (16H), 74 (8), 75 (8H), 67 (Sustain).
 * `params.html`: loading banner (`.wait-banner`) instead of changing the heading; error banner if loading fails. Param description lines in `params_N.txt` must not contain `;` (it is the field separator, a stray one breaks the JSON).
 * Pages poll `/get*_json?cached=1` every 500 ms and refresh when `rev` changes (paused while tab hidden or a slider is being dragged).

**ESP32 Firmware (include/)**
 * `server.h`: routes `/upper.html`, `/lower.html`, `/pedal.html`; JSON `/getupper_json`, `/getlower_json`, `/getpedal_json` (`?cached=1` = no SPI read, returns last values plus `rev`); set handlers `/setupper`, `/setlower`, `/setpedal` (shared helper `panelSetValues()`, with index range checks); `/setpresetupr`, `/setpresetlwr`, `/setpresetped`; `/savepreset`; stubs `/saveupper`, `/savelower`, `/savepedal`.
 * `editArrayRev` (global_vars.h) is incremented when a full edit array arrives (`XRESP_EDIT_ARR`), in `setParamValue()` (single parameter changes from HX3/MIDI) and in `changeValue()` of the menu system, so the web pages follow changes made on the device.

**Open points / considerations**
 * `PEDAL_PRESET_IDX = 271` in server.h is a guess (analogous to 269 upper / 270 lower), marked TODO.  - DONE!
 * "Save Voice" handlers for upper, lower and pedal are stubs, functionality still to be added. - DONE!
 * Other local writers of `hx3EditArray` in menu_items.h (preset/voice/organ/speaker handlers, ~lines 500-560) do not bump `editArrayRev`. Probably not needed, as the HX3 answers with a full edit array (which does), but check if displayed values ever show up late. - OK
 * Polling interval (500 ms) is fine for now; could be slowed down, or polled faster only after a click, if several browsers are open. - OK
 * `data_raw/style.css` is an old copy of the previous style.css and was not updated. - OK
 * Pages were tested on real hardware, all controls work.