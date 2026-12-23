# Building with the Arduino IDE

The sketch is the `Flatpack2_CYD` folder in this repository. It is the same code PlatformIO builds.

## 1. One-time setup

1. **Install the ESP32 board support.** In *File → Preferences → Additional boards manager URLs*, add
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`.
   Then open *Tools → Board → Boards Manager*, search **esp32** and install **esp32 by Espressif Systems**.
   Version **2.0.17** is the known-good choice with TFT_eSPI. 3.x versions may work, but if the screen stays
   white or the board reboots in a loop, go back to 2.0.17.
2. **Install the libraries** with *Tools → Manage Libraries*:
   * **TFT_eSPI** by Bodmer
   * **XPT2046_Touchscreen** by Paul Stoffregen
3. **Configure TFT_eSPI for the CYD.** TFT_eSPI takes its pin and driver settings from a file inside the
   library, not from the sketch:
   * Find your libraries folder. It is usually `Documents/Arduino/libraries/TFT_eSPI/`. *File → Preferences →
     Sketchbook location* shows where.
   * Rename the existing `User_Setup.h` to `User_Setup.h.orig`.
   * Copy `arduino/TFT_eSPI_User_Setup.h` from this repository into that folder and rename it to **`User_Setup.h`**.
   * You must do this again after every TFT_eSPI update. If you forget, the sketch stops with an error telling you so.

## 2. Board settings (Tools menu)

| Setting | Value |
|---|---|
| Board | **ESP32 Dev Module** |
| Upload Speed | 921600 (use 460800 if uploads fail) |
| Flash Size | 4MB |
| Partition Scheme | Default 4MB with spiffs (or "Huge APP") |
| PSRAM | Disabled |
| Port | the CYD's COM / tty port |

## 3. Configure and upload

1. Open `Flatpack2_CYD/Flatpack2_CYD.ino`. The other files (`app.cpp`, `flatpack.cpp`, `flatpack.h`,
   `config.h`) open as tabs.
2. Check the **config.h** tab:
   * `CAN_TX_PIN` / `CAN_RX_PIN` (default IO27 / IO22 on the CN1 connector)
   * `CYD_2USB_BOARD` = 1 if your CYD has both USB-C and micro-USB sockets
   * touch calibration values, if taps land in the wrong place
3. Click **Upload**. If it can't connect, hold the **BOOT** button on the CYD while "Connecting..." appears.
4. Open the Serial Monitor at **115200** baud to see the status lines and the raw touch coordinates.

Remember the power note: don't have USB plugged in while the CYD is also powered from the buck converter,
unless there is a Schottky diode in the buck's 5 V line.
