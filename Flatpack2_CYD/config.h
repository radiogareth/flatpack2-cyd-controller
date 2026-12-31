#pragma once

#define FW_VERSION "1.6"
#define FW_DATE    "2026-12-31"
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

// Display-only voltage calibration: added to the rectifier's own voltage
// reading on the STATUS page (and used for watts). Set it so the screen matches
// a good meter. It does not change the output voltage.
#define VOUT_DISPLAY_OFFSET 0.30f

// Current calibration: added to the rectifier's current reading whenever it
// reports any current (no load still shows 0.0 A). Unlike the voltage offset,
// this IS used by the fast current limit, the watts and the energy totals.
// Measured on the tested unit: 3.0 A on an ammeter with 2.8 A reported.
#define IOUT_OFFSET 0.20f

// Fast CC assist (SETTINGS page toggle). When on, the controller lowers the
// voltage setpoint itself whenever the measured current is over the limit,
// because the rectifier's own current limit takes 10-15 s to pull down.
// Steps are per status frame (~5 per second).
#define CC_ASSIST_DEFAULT   0      // 0 = off on first boot
#define CC_ASSIST_DEADBAND  0.1f   // A - no correction within this of the limit
#define CC_ASSIST_MAX_DOWN  1.0f   // V - largest step down per frame
#define CC_ASSIST_MAX_UP    0.5f   // V - largest step back up per frame (x2 with no load)

// Values used on very first boot (afterwards the last applied values are
// remembered in flash).
#define V_DEFAULT   53.50f
#define I_DEFAULT   10.0f
#define OVP_DEFAULT 59.50f

// ---- Display / touch -------------------------------------------------------
// Panel type. 0 = ILI9341 (original single micro-USB CYD).
//             1 = ST7789 (many dual-USB CYDs with USB-C + micro-USB).
// (PlatformIO's cyd_2usb environment sets this to 1 for you.)
#ifndef CYD_PANEL_ST7789
#define CYD_PANEL_ST7789 0
#endif
// Colour inversion. Default follows the panel type; flip it if a black
// background shows up white.
#ifndef CYD_INVERT
#define CYD_INVERT (CYD_PANEL_ST7789 ? true : false)
#endif
// Touch is calibrated on screen the first time the sketch runs and stored in
// flash. To redo it: DISPLAY page -> TOUCH CAL, or hold a finger on the screen
// while powering up.

// Screen rotation: 1 = landscape, USB on the right. 3 = landscape flipped.
#define SCREEN_ROTATION 1

// ---- Output on/off switch (optional) -----------------------------------------
// Drives an external solid-state DC switch (e.g. W6PQL high-current DC switch)
// in the rectifier's DC output, after the point where the CYD's buck converter
// is fed. Default pin is IO17, the blue LED's pad on the back of the board.
// Set to -1 if no switch is fitted (the button is then hidden).
#ifndef OUTPUT_SWITCH_PIN
#define OUTPUT_SWITCH_PIN 17
#endif
// 1 = pin LOW means output ON (TLP785 GB / SFH617A-3 opto wired 3V3 -> 220R -> LED -> pin;
//     the blue on-board LED also lights while the output is on).
// 0 = pin HIGH means output ON. Only for a driver that stays off while the pin
//     floats at reset. NOT a transistor straight on IO17: the blue LED pulls
//     the floating pin up and can turn it on.
#define OUTPUT_SWITCH_ACTIVE_LOW 1
// The output always starts OFF after power-up or a reset. Switching ON needs
// two taps within 3 s; switching OFF is a single tap.

// ---- Fast over-voltage trip (v1.6 trial) ------------------------------------
// Divider from the rectifier's DC+ (BEFORE the output switch) to IO35 on the
// P3 connector: 100k from DC+ to IO35, 3k9 from IO35 to GND, 10 nF across the
// 3k9. While the output is ON, a fast task switches it OFF if the voltage
// goes over the trip point for OV_CONFIRM_SAMPLES samples in a row (~0.2 ms
// apart), typically within about 2 ms.
#ifndef OV_TRIP_ENABLE
#define OV_TRIP_ENABLE      1        // 0 = build without the ADC trip (plain v1.5 behaviour)
#endif
#define OV_SENSE_PIN        35       // input-only pin, ADC1 - free on the CYD's P3 connector
#define OV_DIVIDER_TOP      100000   // ohms
#define OV_DIVIDER_BOTTOM   3900     // ohms  (57 V -> 2.14 V; full scale ~ 80 V)
#define OV_CONFIRM_SAMPLES  3
// Trip point tracks the voltage you set: Vset + OV_TRIP_MARGIN, but never
// above OV_TRIP_MAX (and always at least 1 V above Vset). Raised immediately when
// you raise the voltage; lowered only once the output has come down.
#define OV_TRIP_MARGIN      3.0f     // V above the set voltage
#define OV_TRIP_MAX         59.0f    // V absolute ceiling
// The ADC reading is cross-checked against the rectifier's own reading. If
// they disagree by more than this for 2 s, the output is switched off and
// can't be switched on (divider fault = no protection).
#define OV_SENSE_TOLERANCE  3.0f     // V

// ---- Misc ------------------------------------------------------------------
#define CYD_LED_R 4    // on-board RGB LED (active low)
#define CYD_LED_G 16
#define CYD_LED_B 17
#define STATUS_TIMEOUT_MS 3000   // rectifier marked offline after this
