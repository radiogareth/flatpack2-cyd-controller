#pragma once
// ============================================================================
//  User configuration - edit this file, not the sources.
// ============================================================================

// ---- CAN transceiver (SN65HVD230 / TJA1051T-3 / any 3.3 V CAN PHY) ---------
// Default uses the CYD's "CN1" 4-pin JST (GND, IO22, IO27, 3V3), so a single
// cable carries power + both signals to the transceiver board.
#define CAN_TX_PIN 27   // ESP32 -> transceiver TXD (CTX)
#define CAN_RX_PIN 22   // transceiver RXD (CRX) -> ESP32
// Alternative: CAN_RX_PIN 35 (P3 connector, input-only pin - fine for RX).

// ---- Flatpack2 login ------------------------------------------------------
// ID the controller assigns to the rectifier when it logs in (1..63).
#define PSU_LOGIN_ID 1

// Serial number of the rectifier. Leave empty ("") to auto-detect it from the
// rectifier's own broadcast frames (recommended). Otherwise enter the 12-digit
// serial printed on the label, e.g. "141471110820".
#define PSU_FIXED_SERIAL ""

// Walk-in (soft start ramp) after a setpoint change: 0 = short (~5 s), 1 = long (~60 s)
#define FP_WALKIN_LONG 0

// How often login + setpoints are refreshed. The rectifier drops the login
// (and reverts to its stored default voltage / full current) after ~15 s
// without a login frame, so keep this well under that.
#define FP_REFRESH_MS 5000

// ---- Limits for the Flatpack2 48/2000 HE ------------------------------------
// Datasheet output range is 43.5 - 57.6 V, 41.7 A max (2000 W). The UI will
// never let you send values outside these.
#define V_MIN     43.5f
#define V_MAX     57.6f
#define I_MIN      1.0f
#define I_MAX     41.7f
#define OVP_MAX   59.5f
#define OVP_MARGIN 0.5f   // OVP is always kept at least this far above Vset

// Values used on very first boot (afterwards the last applied values are
// remembered in flash).
#define V_DEFAULT   53.50f
#define I_DEFAULT   10.0f
#define OVP_DEFAULT 59.50f

// ---- Touch (XPT2046 on its own SPI bus on the CYD) --------------------------
#define XPT_IRQ  36
#define XPT_MOSI 32
#define XPT_MISO 39
#define XPT_CLK  25
#define XPT_CS   33
// Raw touch calibration. Watch the serial monitor ("touch raw x,y") while
// tapping the screen corners if touches land in the wrong place.
#define TOUCH_X_MIN 200
#define TOUCH_X_MAX 3700
#define TOUCH_Y_MIN 240
#define TOUCH_Y_MAX 3800
#define TOUCH_SWAP_XY 0
#define TOUCH_INVERT_X 0
#define TOUCH_INVERT_Y 0

// Board revision. 0 = original single micro-USB CYD (ILI9341).
// 1 = dual-USB (USB-C + micro-USB) CYD: turns on colour inversion.
// (PlatformIO's cyd_2usb environment sets this for you.)
#ifndef CYD_2USB_BOARD
#define CYD_2USB_BOARD 0
#endif

// Screen rotation: 1 = landscape, USB on the right. 3 = landscape flipped.
#define SCREEN_ROTATION 1

// ---- Misc ------------------------------------------------------------------
#define CYD_BACKLIGHT 21
#define CYD_LED_R 4    // on-board RGB LED (active low)
#define CYD_LED_G 16
#define CYD_LED_B 17
#define STATUS_TIMEOUT_MS 3000   // rectifier marked offline after this
