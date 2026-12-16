# CLAUDE.md — ESP32 NES Emulator (nesemu)

## Project Overview
ESP-IDF project that emulates a NES on an ESP32 with an ILI9341 320x240 TFT display.
Based on the nofrendo NES emulator, ported to ESP32; originally an Arduino sketch.

## Build
- **ESP-IDF 5.5.x** (tested with 5.5.6):
  ```
  . ~/esp/esp-idf-v5.5.6/export.sh
  idf.py build
  idf.py -p /dev/ttyUSB0 flash monitor
  ```
- **Entry point**: `main/main.c` (`app_main`: mounts the SD card, `ControllerInit()`, `runMenu()`, `nofrendo_main()`).
  `nesemu.ino` is the old Arduino entry point and is no longer built.
- **Sources**: `src/` and `src/mappers/`, globbed by `main/CMakeLists.txt`. Old nofrendo code: warnings are
  relaxed there and `-fcommon` is needed (tentative definitions in headers).
- **Config**: `config.h` — all pin mappings, feature flags, and controller selection live here.
  `CHEAP_YELLOW_DISPLAY_CONF` picks the CYD pin set; off = the hand-wired ESP32 (LCD reset 16, backlight 4).
- **Partitions**: `partitions.csv`. The selected ROM is copied from the SD card into the `app1` partition and
  memory-mapped, so `app1` must stay.
- **SD card**: ROMs and `roms.txt` live in `ROM_DIR` (`/spiffs/nesemu` = `/nesemu` on the card). The card runs
  at `CONFIG_SD_FREQ_KHZ` (10 MHz): at 20 MHz IDF 5's SCR check fails with a CRC error (0x109) on fly leads.
- **Pins**: GPIO 23 is the LCD's MOSI; nothing else may be wired to it (a pad on 23 blanks the display).

## Key Architecture
- Emulation runs on core 1; video SPI transfer runs as a separate task on core 0 (`RUN_VIDEO_AS_TASK`)
- Frame pacing via FreeRTOS software timer at 60 Hz (`nofrendo_ticks`)
- FreeRTOS scheduler runs at 300 Hz (`CONFIG_FREERTOS_HZ 300`)
- LCD uses VSPI bus at 80 MHz (required for performance)
- ROM files stored on SPIFFS or SD card (FAT, 8.3 filenames), listed in `roms.txt`

## Key Feature Flags (config.h)

| Define | Default | Description |
|--------|---------|-------------|
| `BILINEAR` | defined | Bilinear interpolation for screen scaling (vs nearest-neighbor) |
| `FULL_SCREEN` | `1` | X-axis stretch to fill 320px width (0=off, 1=on at startup) |
| `NES_MAX_SPRITES` | `64` | Max sprites per scanline (default NES is 8; 64 removes flicker) |
| `ROTATE_LCD_180` | defined | Rotate display 180 degrees |
| `RUN_VIDEO_AS_TASK` | `0` | Run SPI transfer as separate task on given core (0 or 1) |
| `USE_SPI_DMA` | undefined | Use DMA for SPI (vs CPU; about equal speed, CPU has lower latency) |
| `USE_OS_SEMAPHORES` | undefined | Use FreeRTOS semaphores between tasks (seems slower) |
| `CONFIG_SOUND_ENABLED` | undefined | Enable I2S audio on GPIO 25/26 |
| `BOOT_ROM` | `0` | Index of ROM to boot directly (skips menu selection) |
| `SKIP_MENU` | undefined | Skip menu entirely, boot ROM at hardcoded path |
| `CHEAP_YELLOW_DISPLAY_CONF` | undefined | Alternate pin config for "Cheap Yellow Display" ESP32 board |
| `PAL` | undefined | PAL timing; NTSC used if not defined |

## Controllers
Only one controller type can be active at a time — set via `#define` in `config.h`.

| Define | Type | Notes |
|--------|------|-------|
| `CONFIG_HW_CONTROLLER_NES` | NES controller | Active-low, shift-register |
| `CONFIG_HW_CONTROLLER_SNES` | SNES controller | Active-low, shift-register |
| `CONFIG_HW_CONTROLLER_PSX` | PSX/PS2 controller | SPI protocol |
| `CONFIG_HW_CONTROLLER_GPIO` | Raw GPIO buttons | Direct pin reads |
| `CONFIG_HW_CONTROLLER_NESMINI` | NES Classic Mini (I2C) | Active-high; driver in `Controller.c` |

### NESMINI I2C Notes (important)
- Uses Wii extension controller protocol over I2C at address `0x52`, IDF 5 `i2c_master` driver
  (ported from pico-tunes `backend/restouch/kbd.c`)
- Set-up: `{0xf0,0x55}`, `{0xfb,0x00}`, `{0xfe,0x03}` with 10 ms between the writes — a missed one can leave the
  pad in another report format; `{0xfe,0x03}` selects 8-byte reports (buttons active low in bytes 6 and 7)
- Hot-pluggable: set-up is retried every second until the pad answers. A NACK means absent; after 3 timeouts in a
  row the bus is reset (`i2c_master_bus_reset`)
- `NESMINI_poll()` reads the pad at most every 10 ms and returns the cached state in between: the boot menu calls
  `ReadControllerInput()` 60 times per redraw and one read takes ~1.5 ms
- `NESMINI_poll()` returns 1 in a bit position when that button is pressed, so `ReadControllerInput()` uses
  `bit` directly (no `!`)
- `ControllerInit()` runs again when a game starts (`video_audio.c`); `NESMINI_init()` keeps the existing bus
- Pins: SDA=GPIO21, SCL=GPIO22 (CYD: SDA=22, SCL=27 on CN1)

## Button/Input Convention
`ReadControllerInput()` returns a 16-bit value starting at `0xFFFF` (PSX active-low convention).
Pressed buttons are represented by their bit being **cleared** (subtracted from 0xFFFF).
- PSX and NES/SNES controllers: raw values are active-low → use `!bit` to detect press
- NESMINI: poll returns active-high → use `bit` directly (no `!`) to detect press

### Button Combos
- **Menu toggle**: SELECT+LEFT (NES/NESMINI), L button (SNES), L1 (PSX)
- **Power/sleep**: SELECT+START (NES/NESMINI), R button (SNES), R1 (PSX)

### In-Game Overlay Menu (when showMenu is true)
Toggled by the MENU_BUTTON combo. Controls while menu is open:
- Up/Down: volume (0–4)
- Left/Right: brightness (0–4)
- A: toggle progressive/interlaced update mode
- B: toggle X-axis stretch
- TurboA/TurboB: cycle turbo speed (0–5)

## Sound
- I2S audio on GPIO 25/26. Enable with `#define CONFIG_SOUND_ENABLED` in `config.h`
- Do not assign anything else to pins 25/26 when sound is enabled

## Important Files
| File | Purpose |
|------|---------|
| `config.h` | All hardware config, pin maps, feature flags |
| `main/main.c` | IDF entry point, SD card mount |
| `src/Controller.c` | Controller init, polling, `ReadControllerInput()`, in-game overlay menu logic |
| `src/pretty_effect.c` | Menu renderer: splash screen, ROM list display, user input handling for menu |
| `src/video_audio.c` | LCD blit and audio output |
| `src/menu.c` | ROM list loading (`roms.txt`), `runMenu()` entry point |
| `src/spi_lcd.c` | Low-level SPI/LCD driver, backlight PWM |
| `src/nes.c` | Main emulation loop, `osd_getinput()` |
