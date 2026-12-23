# Building with the Arduino IDE

The sketch is the `Flatpack2_CYD` folder in this repository. It is the same code PlatformIO builds.
**No library files need editing.** The display and touch are set up inside the sketch (`cyd_display.h`) using LovyanGFX,
so your other TFT_eSPI sketches are not affected.

## 1. One-time setup

1. **ESP32 board support.** In *File → Preferences → Additional boards manager URLs*, add
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`.
   Then open *Tools → Board → Boards Manager* and install **esp32 by Espressif Systems**. Both 2.0.x and 3.x should work.
2. **Library.** Install **LovyanGFX** by lovyan03 with *Tools → Manage Libraries*. It drives both the display
   and the touch screen, so it's the only library needed.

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

1. Open `Flatpack2_CYD/Flatpack2_CYD.ino`. The other files open as tabs.
2. Check the **config.h** tab:
   * `CAN_TX_PIN` / `CAN_RX_PIN` (default IO27 / IO22 on the CN1 connector)
   * `CYD_PANEL_ST7789` = 1 if your CYD has both USB-C and micro-USB sockets and the picture is garbled with 0
     (that board revision often uses an ST7789 panel). Flip `CYD_INVERT` if a black background shows as white.
   * `SCREEN_ROTATION` (1 or 3) if the picture is upside down
3. Click **Upload**. If it can't connect, hold the **BOOT** button on the CYD while "Connecting..." appears.
4. On first boot, tap the four arrow tips to calibrate the touch screen. It's saved in flash. To redo it, use
   **TOUCH CAL** on the DISPLAY page, or hold a finger on the screen while powering up.
5. Open the Serial Monitor at **115200** baud to see the status lines.

Remember the power note: don't have USB plugged in while the CYD is also powered from the buck converter,
unless there is a Schottky diode in the buck's 5 V line.
