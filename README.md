# CHESS32 // ESP32 Offline Wi-Fi Chess

**Chess32** is a self-hosted, 2-player local multiplayer chess game running entirely on an ESP32. It broadcasts its own Wi-Fi Access Point and serves a dark-mode, Teenage Engineering / Rabbit R1-inspired chess interface—complete with smooth piece animations, full chess rules, and synthesized retro sound effects, with zero internet required.

## Features

- **100% Offline Multiplayer:** Runs on the ESP32's local SoftAP (`192.168.4.1`). No router, app install, or internet needed.
- **Hardware Standby Toggle:** Press the ESP32's built-in `BOOT` button (GPIO 0) to toggle the server on and off.
  - **Solid LED:** Standby mode (Wi-Fi off).
  - **Slow Blinking LED:** Server active and ready for players.
- **Full Chess Engine:** Built-in legal move validation, check/checkmate/stalemate detection, castling, *en passant*, and an interactive pawn promotion picker.
- **Auto-Flipping Board & Reconnect Sync:** Player 1 plays **WHITE** and Player 2 plays **ORANGE (Black)** with an automatically flipped board. The ESP32 caches the latest board state so a player can reconnect without losing the match.
- **2-Player Room Lock:** Strictly supports 2 active players; a 3rd device trying to join sees a `ROOM // FULL` overlay.
- **Tactile UI & Retro SFX:** Features gliding piece animations, move/capture hints, captured piece trays, a `NEW MATCH` reset button, and toggleable Web Audio API synth sound effects.

## Hardware & Software Requirements

- **Board:** Any standard ESP32 development board (uses built-in `BOOT` button on GPIO 0 and onboard LED on GPIO 2).
- **IDE:** Arduino IDE with the ESP32 board package installed.
- **Library:** `WebSockets` by Markus Sattler (install via Arduino Library Manager).

## Quick Start

1. Clone this repository and open the `.ino` file in Arduino IDE.
2. Install the **WebSockets** library by Markus Sattler.
3. Select your ESP32 board and COM port, then click **Upload**.
4. Once booted (LED stays solid), press the **BOOT** button on the ESP32 to start the server (LED starts blinking slowly).
5. Connect both phones or laptops to the Wi-Fi network:
   - **SSID:** `Chess32`
   - **Password:** `test1234`
6. Open a browser on both devices and go to:
   ```text
   [http://192.168.4.1](http://192.168.4.1)
