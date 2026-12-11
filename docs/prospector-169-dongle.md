# 1.69-inch no-touch Prospector Dongle

## Current nice!nano v2 wiring

Correction: this PCB requires the author's `eyelash_nano` board, pinned to
zmk-board-eyelash 5603ac98d6f65550efc4045194fccf8a289f8c54 from v4.0.
Its REG0/VDDH and external-power definitions replace the standard nice!nano
board definition. BLK P0.23 uses inverted PWM, matching ZMK-DONGLE-LCD.
I2C0 is disabled entirely because there is no touch or ambient-light sensor.
These settings supersede the standard nice!nano and active-high notes below.

The current portrait target uses `nice_nano//zmk` (nice!nano v2 nRF52840),
not XIAO. SCL=P0.19, SDA/MOSI=P0.07, DC=P0.14, RES=P0.03,
CS=P0.17 and BLK=P0.23. Backlight is active high. This supersedes the
historical XIAO wiring below. The portrait layout and rounded-corner margins
are retained. Only the receiver is built.

Base: codex/zmk04-dya-Prospector-dongle. This is a USB keyboard split central, not the standalone BLE Scanner. Builds only velvet_prospector_dongle_169.uf2 for XIAO nRF52840; no keyboard-half or reset images are built. Keep the existing Velvet keymap and WALL-E theme.

Photo identifies the actual panel as ST7789V3 240x280; the earlier Waveshare product link says ST7789V2, so physical color/offset/backlight validation remains necessary. Reuse the ST7789 driver and existing portrait-native geometry (240x280, offsets 0/20); the renderer retains its landscape rotation. SPI is limited to 20 MHz. This is an initial hardware profile, not a claim that V2/V3 analog initialization is identical.

| Module pin | XIAO pin |
| --- | --- |
| BLK | D6 / P1.11, active high |
| CS | D9 / P1.10 |
| DC | D0 / P0.02 |
| RES | D1 / P0.28 |
| SDA (SPI MOSI) | D10 / P1.15 |
| SCL (SPI SCK) | D8 / P1.13 |
| VCC | existing compatible supply; confirm module voltage specification |
| GND | GND |

Touch and APDS9960 nodes are disabled; brightness is fixed at 60 percent. There is no touch-based page/layer selector; keyboard/DYA actions remain available. The extra LCD shield loads last and removes the old inverted backlight polarity and redundant MISO mapping (the LCD is write-only and D9 is CS). Base pin definitions and old branches are preserved. No bootloader changes are needed.

After flashing, verify image position, colors, brightness, DYA connectivity and both-half input. Build and generated-device-tree checks do not prove physical operation. Only this receiver is built; reuse matching Velvet peripheral firmware.

## Portrait WALL-E layout

The display now rotates clockwise 90 degrees from the previous landscape view,
using a 240x280 portrait canvas with the wider physical bezel at the bottom.
The screen uses a black background, yellow robot-eye header, centered layer name,
WPM strip and stacked left/right battery cards. The previous left-edge black
compensation proposal is superseded by this portrait layout. Panel RAM offsets
remain 0/20; physical orientation and corner clearance require a device check.
This change has not triggered a firmware build.

## Wiring correction

LCD DC is connected to D0 and RES to D1. The panel has no IRQ pin; D0 carries command/data selection, not touch interrupts. The first build inherited DC=D7 and RES=D3 and does not match this wiring. This revision overrides the MIPI DBI control GPIOs to D0/D1 while preserving CS=D9, SCK=D8, MOSI=D10 and BLK=D6. Touch remains disabled. Do not reuse the earlier UF2 for this wiring.
