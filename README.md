# HX3 WiFi MenuPanel

<img src="/pics/wifi_esp_00.jpg" width="800">

### Approach for a web- and GUI-based Menu Panel with ESP32 and color TFT display for the HX3 electronic organ (FPGA based)

Uses the [TFT_eSPI framework from Bodmer](https://github.com/Bodmer/TFT_eSPI/). Evironments for 320x240, 320x170 (ST7789) and 428x142 (NV3007) color TFTs available. TFT_eSPI does not offer a built-in driver for the newer NV3007 display, so place files from supplied in /tft_driver/NV3007_DRIVER directory in the appropriate locations in .pio/libdeps/hx3_esp32_nv3007/TFT_eSPI directory of your project when using **[env:hx3_esp32_nv3007]** Platformio environment setting.

Replaces older design with legacy 16x2 text-only LCD. Communicates through SPI with STM32 firmware with very fast data transfers and through TWI/I2C with STM32 bootloader and offers a comprehensive GUI, using the same controls (encoder knob, up/down buttons) as the old HX3 MenuPanel. It will fit in any HX3 MIDI Expander ("Plexi"); a special version with a wide, narrow TFT (NV3007) is planned for other installations. Both use the same PCB, available soon.

The HX3 WiFi MenuPanel requires a new STM32 Bootloader (version 1.21 and up) installed on the mainboard MCU, otherwise updates are not possible. Version #1.21 is still compatible with older LCD MenuPanels. Installation of bootloader (*HX37_bootloader.bin*) can only be done in factory or by use of an ST-Link compatible programmer. Update the FPGA (and FPGA failsafe) to #02112026 in the old-fashioned way (by SD Card or HX3 Manager) before connecting the HX3 WiFi MenuPanel. The DSP does not need a new bootloader or firmware; version x1.27 is OK.

### Functional Description

In **Bootloader Mode**, communication to mainboard MCU is very basic (reports menu status, menu position and encoder button press through TWI status byte and displays messages sent by TWI) due to bootloader size restrictions. Also, a corrupted FPGA will not be functional, so it cannot be used for communications. When the ESP32 on HX3 WiFi MenuPanel detects the bootloader running, it switches to a minimal menu where only bootloeder functions can be obtained.

On **updates via web browser**, the ESP32 will buffer incoming data to a dedicated region within the 64 Mbyte DSP flash, while the DSP is halted. **This terminates a USB MIDI connection.** The ESP32 converts non-DFU files (uploaded binary *.BIN* or *.DAT*) on-the-fly to valid DFU structures so they can be handled the same way. It provides a list where each file should be placed in FPGA flash (DFUDL = Device Firmware Update Data List). In case a new main firmware was uploaded, the bootloader is called so the STM32 MCU can flash itself. Other files (like wavesets or taperings) may not need the bootloader, so the main firmware continues when ESP32 unpacks the data from DSP flash to FPGA flash.

In **normal operation**, communication is established through command/data FIFOs in FPGA using SPI (MCU STM32 is always master) available from FPGA version #02112026 and up. The main firmware can exchange HX3 commands or large chunks of data (array contents, update data) through dedicated FPGA FIFOs of 4096 Bytes each, one for MCU to ESP32 and one for ESP32 to ESP direction. As data transfers are very fast, a preset change will always transfer full edit array contents, so displayed data is always consistent.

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
 * All pages use the single stylesheet `style.css` (`style.css.gz` is regenerated automatically by the PlatformIO build, the server prefers the `.gz` file). `panel.css` and `panel.html` are gone.
 * `index.html` (with logo), `params.html`, `upper.html`, `lower.html`, `pedal.html` share the "panel" look: `.panel`, `.panel-header`, `.panel-section`, `.btn`, link bar `li.panel-links` (current page bold/unlinked).
 * `upper.html`: Vibrato switches (left), upper drawbars + presets + "Save Voice" (middle), percussion, vibrato mode rotary, "Save to Preset" + number input (right). The number input shows `hx3EditArray[268]`; "Save to Preset" saves the overall preset (`/savepreset`), "Save Voice" is separate.
 * `lower.html` / `pedal.html`: same three-column grid with empty left/right sections (fixed widths 126/290 px in CSS) so drawbar spacing is identical on all three pages. Empty sections are hidden on narrow screens.
 * Pedal drawbar indices in hx3EditArray: 72 (16), 73 (16H), 74 (8), 75 (8H), 67 (Sustain).
 * `params.html`: loading banner (`.wait-banner`) instead of changing the heading; error banner if loading fails. Param description lines in `params_N.txt` must not contain `;` (it is the field separator, a stray one breaks the JSON).
 * Pages poll `/get*_json?cached=1` every 500 ms and refresh when `rev` changes (paused while tab hidden or a slider is being dragged).

**ESP32 Firmware (include/)**
 * `server.h` is the umbrella for the web server parts: `server_wifi.h` (WLAN, OTA), `server_upload.h` (uploads), `server_html.h` (template processors, param file helpers), `server_routes_system.h` / `server_routes_params.h` / `server_routes_panels.h` (routes), `init_server()` calls them in this order. `menu_items.h` likewise includes `menu_table.h` (menu table), `menu_bootloader.h`, `menu_actions.h`, `menu_screensaver.h`.
 * Routes: `/upper.html`, `/lower.html`, `/pedal.html`; JSON `/getupper_json`, `/getlower_json`, `/getpedal_json` (`?cached=1` = no SPI read, returns last values plus `rev`); set handlers `/setupper`, `/setlower`, `/setpedal` (shared helper `panelSetValues()`, with index range checks); `/setpresetupr`, `/setpresetlwr`, `/setpresetped`; `/savepreset`; `/saveupper`, `/savelower`, `/savepedal` (all in `server_routes_panels.h`).
 * `editArrayRev` (global_vars.h) is incremented when a full edit array arrives (`XRESP_EDIT_ARR`), in `setParamValue()` (single parameter changes from HX3/MIDI) and in `changeValue()` of the menu system, so the web pages follow changes made on the device.

**Open points / considerations**
 * `PEDAL_PRESET_IDX = 271` in server.h is a guess (analogous to 269 upper / 270 lower), marked TODO.  - DONE!
 * "Save Voice" handlers for upper, lower and pedal are stubs, functionality still to be added. - DONE!
 * Other local writers of `hx3EditArray` in menu_items.h (preset/voice/organ/speaker handlers, ~lines 500-560) do not bump `editArrayRev`. Probably not needed, as the HX3 answers with a full edit array (which does), but check if displayed values ever show up late. - OK
 * Polling interval (500 ms) is fine for now; could be slowed down, or polled faster only after a click, if several browsers are open. - OK
 * `data_raw/style.css` is an old copy of the previous style.css and was not updated. - OK
 * Pages were tested on real hardware, all controls work.

**Streamlining / simplification ideas** (project is nearly finished and works on hardware, so keep changes low-risk)
 * `upper.html`, `lower.html` and `pedal.html` are nearly identical; could become one page template with a manual parameter (shared JS in a single `.js` file). - TBD, pages may extended later for other organ GUIs.
 * Move inline `<script>` blocks and inline `style=` attributes (e.g. link buttons on the Board Info page) from the HTML pages into `style.css` / a shared script, so they are cached and compressed once.
 * ~~Generate `*.gz` files automatically~~ - DONE: `scripts/gzip_data.py` (PlatformIO `extra_scripts`, see `platformio.ini`) rewrites `data/style.css.gz`, `favicon.ico.gz` and `logo.gif.gz` on every PlatformIO run (build, buildfs, uploadfs) if the source file changed. Edit only the uncompressed files.
 * Remove or archive obsolete folders/files (`data_unused/`, `test/unused/`, `docs/menuItems_old.xlsx`, the `.lnk` shortcuts) from the repository.
 * `params_0.txt` ... `params_9.txt`: check for duplicated entries that could be shared between lists.
 * ~~Split `server.h` and `menu_items.h`~~ - DONE: header-only parts, still one translation unit (no linkage changes). `server.h` includes `server_wifi.h`, `server_upload.h`, `server_html.h`, `server_routes_system.h`, `server_routes_params.h`, `server_routes_panels.h`; `menu_items.h` includes `menu_table.h`, `menu_bootloader.h`, `menu_actions.h`, `menu_screensaver.h`. Further step would be real `.cpp` files with `extern` declarations for the globals.