// ============================================================================
//  Eltek Flatpack2 48/2000 HE touch controller for the ESP32-2432S028R (CYD)
//
//  * Logs into the rectifier over CAN (auto-detects its serial number)
//  * Sets output voltage, current limit and over-voltage protection
//  * Shows output V / A / W, mains input voltage, temperatures, energy,
//    state and decoded warnings/alarms
//
//  See README.md for wiring and SAFETY notes before connecting anything.
// ============================================================================
#include <Arduino.h>
#include <SPI.h>
#include <Preferences.h>
#include <esp_system.h>
#include "config.h"
#include "cyd_display.h"
#include "flatpack.h"
#include "ovp.h"

CydDisplay tft;
Preferences prefs;
Flatpack fp;

// ---- Colours (RGB565) -------------------------------------------------------
#define C_BG      0x0862   // near-black navy
#define C_PANEL   0x18E4
#define C_EDGE    0x3186
#define C_TEXT    0xFFFF
#define C_DIM     0x8C51
#define C_GREEN   0x07E0
#define C_CYAN    0x07FF
#define C_AMBER   0xFD20
#define C_RED     0xF8A2
#define C_BLUE    0x3A7F
#define C_BTN     0x2A0B
#define C_BTN_DN  0x4B5F

// Colour choices for the big V / A / W readings (DISPLAY page)
struct NamedColour { uint16_t c; const char* name; };
static const NamedColour PALETTE[] = {
  {0x07FF, "Cyan"},   {0xFFE0, "Yellow"}, {0x07E0, "Green"},  {0xFFFF, "White"},
  {0xFD20, "Orange"}, {0xF800, "Red"},    {0xF81F, "Magenta"},{0x5D1F, "Sky blue"},
  {0xFC18, "Pink"},   {0xAFE5, "Lime"},   {0xC618, "Silver"}, {0xFEA0, "Gold"},
};
static const int N_PALETTE = sizeof(PALETTE) / sizeof(PALETTE[0]);
static uint8_t colIdx[3] = {0, 1, 2};   // V, A, W - saved in flash
static uint8_t brightness = 100;        // percent - saved in flash
static inline uint16_t colV() { return PALETTE[colIdx[0]].c; }
static inline uint16_t colA() { return PALETTE[colIdx[1]].c; }
static inline uint16_t colW() { return PALETTE[colIdx[2]].c; }

// Diagnostics shown on the ALARMS page
static uint32_t bootCount = 0;
static const char* resetReason = "?";

enum Page { PAGE_DASH, PAGE_SET, PAGE_INFO, PAGE_DISP };
static Page page = PAGE_DASH;

// ---- Buttons ----------------------------------------------------------------
enum BtnId {
  B_NAV_DASH, B_NAV_SET, B_NAV_INFO, B_NAV_DISP,   // same order as Page
  B_V_DN, B_V_UP, B_I_DN, B_I_UP, B_O_DN, B_O_UP, B_APPLY, B_SAVEDEF,
  B_RST_E, B_TCAL, B_ASSIST, B_OUTPUT, B_CALADC,
  B_CV_DN, B_CV_UP, B_CA_DN, B_CA_UP, B_CW_DN, B_CW_UP, B_BR_DN, B_BR_UP,
};
struct Btn { int16_t x, y, w, h; const char* label; BtnId id; bool repeat; };

static const Btn navBtns[] = {
  {2, 208, 78, 30, "STATUS", B_NAV_DASH, false},
  {82, 208, 78, 30, "SETTINGS", B_NAV_SET, false},
  {162, 208, 78, 30, "ALARMS", B_NAV_INFO, false},
  {242, 208, 76, 30, "DISPLAY", B_NAV_DISP, false},
};
static const int ROW_Y[3] = {30, 70, 110};
static const Btn setBtns[] = {
  {88, 30, 52, 38, "-", B_V_DN, true},  {262, 30, 52, 38, "+", B_V_UP, true},
  {88, 70, 52, 38, "-", B_I_DN, true},  {262, 70, 52, 38, "+", B_I_UP, true},
  {88, 110, 52, 38, "-", B_O_DN, true}, {262, 110, 52, 38, "+", B_O_UP, true},
  {214, 151, 100, 24, "", B_ASSIST, false},          // label drawn by drawAssistBtn()
  {6, 178, 150, 27, "APPLY", B_APPLY, false},
  {164, 178, 150, 27, "SAVE AS PSU DEFAULT", B_SAVEDEF, false},
};
static const Btn dashBtns[] = {
  {166, 172, 146, 27, "", B_OUTPUT, false},          // label drawn by drawOutputBtn()
};
static const Btn infoBtns[] = {
  {214, 172, 102, 32, "RESET kWh", B_RST_E, false},
#if OV_TRIP_ENABLE
  {120, 150, 84, 48, "CAL ADC", B_CALADC, false},
#endif
};
static const int DISP_Y[4] = {32, 74, 116, 160};
static const Btn dispBtns[] = {
  {88, 32, 52, 38, "<", B_CV_DN, false},  {262, 32, 52, 38, ">", B_CV_UP, false},
  {88, 74, 52, 38, "<", B_CA_DN, false},  {262, 74, 52, 38, ">", B_CA_UP, false},
  {88, 116, 52, 38, "<", B_CW_DN, false}, {262, 116, 52, 38, ">", B_CW_UP, false},
  {88, 160, 40, 38, "-", B_BR_DN, true},  {172, 160, 40, 38, "+", B_BR_UP, true},
  {218, 160, 96, 38, "TOUCH CAL", B_TCAL, false},
};

// Editable values on the settings page (applied with APPLY)
static float editV, editI, editOvp;
static uint32_t saveDefArmedMs = 0;
static uint32_t toastUntil = 0;

// ---- Drawing helpers --------------------------------------------------------
static void drawBtn(const Btn& b, bool down, uint16_t fill = C_BTN) {
  tft.fillRoundRect(b.x, b.y, b.w, b.h, 6, down ? C_BTN_DN : fill);
  tft.drawRoundRect(b.x, b.y, b.w, b.h, 6, C_EDGE);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(C_TEXT);
  int font = (strlen(b.label) <= 1) ? 4 : 2;
  tft.drawString(b.label, b.x + b.w / 2, b.y + b.h / 2 + (font == 4 ? 1 : 0), font);
}

static void panel(int x, int y, int w, int h, const char* label) {
  tft.fillRoundRect(x, y, w, h, 8, C_PANEL);
  if (label) {
    tft.setTextDatum(TL_DATUM);
    tft.setTextColor(C_DIM, C_PANEL);
    tft.drawString(label, x + 8, y + 5, 2);
  }
}

// Text with padding so updates overwrite the old value without flicker
static void val(const char* s, int x, int y, int font, uint16_t fg, uint16_t bg, int datum, int pad) {
  tft.setTextDatum(datum);
  tft.setTextColor(fg, bg);
  tft.setTextPadding(pad);
  tft.drawString(s, x, y, font);
  tft.setTextPadding(0);
}

static uint16_t stateColour(uint8_t s) {
  switch (s) {
    case FP_STATE_NORMAL:  return C_GREEN;
    case FP_STATE_WALKIN:  return C_CYAN;
    case FP_STATE_WARNING: return C_AMBER;
    case FP_STATE_ALARM:   return C_RED;
    default:               return C_BLUE;
  }
}

static void drawHeader() {
  const FpStatus& s = fp.status();
  tft.fillRect(0, 0, 320, 27, C_PANEL);
  tft.setTextDatum(ML_DATUM);
  tft.setTextColor(C_TEXT, C_PANEL);
  tft.drawString("FLATPACK2", 6, 13, 2);
  char buf[32];
  if (s.busOff) snprintf(buf, sizeof buf, "CAN BUS-OFF");
  else snprintf(buf, sizeof buf, "SN %s", fp.serialString().c_str());
  tft.setTextColor(s.busOff ? C_RED : C_DIM, C_PANEL);
  tft.drawString(buf, 88, 13, 2);
  uint16_t c = stateColour(s.state);
  // State 0x08 with only the "Current limit" warning bit set is the rectifier
  // running in constant current, not a fault: say so plainly.
  bool ccOnly = s.state == FP_STATE_WARNING && s.warnBits[0] == 0x80 && s.warnBits[1] == 0 &&
                s.alarmBits[0] == 0 && s.alarmBits[1] == 0;
  tft.fillRoundRect(228, 4, 88, 19, 9, c);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(0x0000, c);
  tft.drawString(ccOnly ? "CC LIMIT" : Flatpack::stateName(s.state), 272, 14, 2);
}

static void drawNav() {
  tft.fillRect(0, 205, 320, 35, C_BG);
  for (auto& b : navBtns) drawBtn(b, false, (b.id == (BtnId)page) ? C_EDGE : C_BTN);
}

// ---- Output switch ----------------------------------------------------------
static bool outputOn = false;
static uint32_t outputArmedMs = 0;
static const bool HAVE_OUTPUT_SWITCH = OUTPUT_SWITCH_PIN >= 0;

static void writeOutputPin(bool on) {
#if OUTPUT_SWITCH_PIN >= 0
  bool level = OUTPUT_SWITCH_ACTIVE_LOW ? !on : on;
  digitalWrite(OUTPUT_SWITCH_PIN, level ? HIGH : LOW);
#else
  (void)on;
#endif
}

// Fast over-voltage trip (v1.6). ovpShown latches "OVP TRIP" on the button
// until the next tap; senseFault blocks ON when the ADC disagrees with the PSU.
static bool ovpShown = false;
static bool senseFault = false;

static void setOutput(bool on) {
  if (on) { Ovp::clearTrip(); Ovp::arm(true); writeOutputPin(true); }
  else    { writeOutputPin(false); Ovp::arm(false); }
  outputOn = on;
}

static void drawOutputBtn(bool down) {
  if (!HAVE_OUTPUT_SWITCH) return;
  Btn b = dashBtns[0];
  bool armed = !outputOn && outputArmedMs && millis() - outputArmedMs < 3000;
  if (!outputOn && !armed && (ovpShown || senseFault)) {
    b.label = ovpShown ? "OVP TRIP" : "OVP SENSE?";
    drawBtn(b, down, C_RED);
    return;
  }
  b.label = outputOn ? "OUTPUT ON" : (armed ? "TAP AGAIN: ON" : "OUTPUT OFF");
  drawBtn(b, down, outputOn ? 0x0320 : (armed ? 0x8200 : 0x6000));
}

// Trip point tracks the chosen voltage: Vset + margin, capped at OV_TRIP_MAX.
// Raised at once (before the new voltage is sent); lowered only once the
// measured voltage has been below the new point for 300 ms, so turning the
// voltage down can't trip the output while the PSU is still coming down.
static float tripWanted() {
  float want = fp.targetV() + OV_TRIP_MARGIN;
  if (want > OV_TRIP_MAX) want = OV_TRIP_MAX;
  if (want < fp.targetV() + 1.0f) want = fp.targetV() + 1.0f;
  return want;
}

static void trackTrip(bool raiseNow) {
#if OV_TRIP_ENABLE
  static uint32_t belowSince = 0;
  float want = tripWanted();
  (void)raiseNow;                                  // raising is always immediate
  if (want >= Ovp::trip() || !outputOn) {          // raise, or anything while OFF
    Ovp::setTrip(want);
    belowSince = 0;
    return;
  }
  if (Ovp::volts() < want - 0.5f) {
    if (!belowSince) belowSince = millis();
    else if (millis() - belowSince > 300) { Ovp::setTrip(want); belowSince = 0; }
  } else {
    belowSince = 0;
  }
#else
  (void)raiseNow;
#endif
}

// Cross-check the ADC against the PSU's own reading (both measure the PSU side
// of the switch, so this works with the output off too).
static void checkSense() {
#if OV_TRIP_ENABLE
  static uint32_t badSince = 0;
  const FpStatus& s = fp.status();
  if (!s.online || s.vOut < 30.0f) { badSince = 0; return; }
  bool bad = fabsf(Ovp::volts() - (s.vOut + VOUT_DISPLAY_OFFSET)) > OV_SENSE_TOLERANCE;
  if (!bad) {
    badSince = 0;
    if (senseFault) { senseFault = false; drawOutputBtn(false); }
    return;
  }
  if (!badSince) { badSince = millis(); return; }
  if (millis() - badSince > 2000 && !senseFault) {
    senseFault = true;
    if (outputOn) { setOutput(false); Serial.println("[OVP] sense fault: output OFF"); }
    Serial.printf("[OVP] ADC %.2f V vs PSU %.2f V\n", Ovp::volts(), s.vOut + VOUT_DISPLAY_OFFSET);
    drawOutputBtn(false);
  }
#endif
}

// ---- Status page ------------------------------------------------------------
static int dashRowY(int i) { return HAVE_OUTPUT_SWITCH ? 119 + i * 17 : 119 + i * 20; }

static void drawDashStatic() {
  panel(4, 31, 154, 78, "OUTPUT VOLTS");
  panel(162, 31, 154, 78, "OUTPUT AMPS");
  panel(4, 113, 154, 89, "OUTPUT WATTS");
  panel(162, 113, 154, 89, nullptr);
  const char* lbl[4] = {"Mains", "Intake", "Outlet", "Energy"};
  const int rows = HAVE_OUTPUT_SWITCH ? 3 : 4;      // energy moves to ALARMS if the button is shown
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(C_DIM, C_PANEL);
  for (int i = 0; i < rows; i++) tft.drawString(lbl[i], 170, dashRowY(i), 2);
  drawOutputBtn(false);
}

static void updateDash() {
  const FpStatus& s = fp.status();
  char b[24];
  bool on = s.online;
  const float vShown = s.vOut + VOUT_DISPLAY_OFFSET;   // display-only calibration
  if (on) snprintf(b, sizeof b, "%.2f", vShown); else strcpy(b, "--.--");
  val(b, 150, 54, 7, colV(), C_PANEL, TR_DATUM, 140);
  if (on) snprintf(b, sizeof b, "%.1f", s.iOut); else strcpy(b, "--.-");
  val(b, 308, 54, 7, colA(), C_PANEL, TR_DATUM, 140);
  float w = vShown * s.iOut;
  if (on) snprintf(b, sizeof b, "%d", (int)lroundf(w)); else strcpy(b, "----");
  val(b, 150, 136, 7, colW(), C_PANEL, TR_DATUM, 140);

  // Constant-current indicator on the amps tile
  // Only the rectifier's own "Current limit" flag counts. Comparing the
  // reading with the setpoint lit falsely at low limits (0.7 A vs 1 A).
  // The fast-limit assist pulling the voltage down also counts.
  bool inLimit = on && ((s.state == FP_STATE_WARNING && (s.warnBits[0] & 0x80)) || fp.assistActive());
  val(inLimit ? "LIMIT" : "", 308, 36, 2, C_AMBER, C_PANEL, TR_DATUM, 44);

  if (fp.assistActive())
    snprintf(b, sizeof b, "Fast limit: %.1f V", fp.commandV() + VOUT_DISPLAY_OFFSET);
  else
    snprintf(b, sizeof b, "Set %.2fV  %.1fA", fp.targetV(), fp.targetI());
  val(b, 12, 186, 2, C_DIM, C_PANEL, TL_DATUM, 140);

  if (on) snprintf(b, sizeof b, "%u V~", s.vIn); else strcpy(b, "--");
  val(b, 308, dashRowY(0), 2, C_TEXT, C_PANEL, TR_DATUM, 80);
  if (on) snprintf(b, sizeof b, "%d C", s.tIntake); else strcpy(b, "--");
  val(b, 308, dashRowY(1), 2, C_TEXT, C_PANEL, TR_DATUM, 80);
  if (on) snprintf(b, sizeof b, "%d C", s.tOutlet); else strcpy(b, "--");
  val(b, 308, dashRowY(2), 2, s.tOutlet >= 70 ? C_AMBER : C_TEXT, C_PANEL, TR_DATUM, 80);
  if (!HAVE_OUTPUT_SWITCH) {
    if (s.energyWh < 1000) snprintf(b, sizeof b, "%.0f Wh", s.energyWh);
    else snprintf(b, sizeof b, "%.2f kWh", s.energyWh / 1000.0);
    val(b, 308, dashRowY(3), 2, C_TEXT, C_PANEL, TR_DATUM, 80);
  }
  // Disarm the ON confirmation after 3 s
  if (outputArmedMs && millis() - outputArmedMs >= 3000) { outputArmedMs = 0; drawOutputBtn(false); }
}

// ---- Settings page ----------------------------------------------------------
static void drawAssistBtn(bool down) {
  Btn b = setBtns[6];
  b.label = fp.assist() ? "ON" : "OFF";
  drawBtn(b, down, fp.assist() ? 0x0320 : C_BTN);
}

static void drawSetRow(int row) {
  float v[3] = {editV, editI, editOvp};
  float applied[3] = {fp.targetV(), fp.targetI(), fp.targetOvp()};
  int y = ROW_Y[row];
  char b[16];
  if (row == 1) snprintf(b, sizeof b, "%.1f A", v[row]);
  else snprintf(b, sizeof b, "%.2f V", v[row]);
  bool pending = fabsf(v[row] - applied[row]) > 0.001f;
  tft.fillRoundRect(142, y, 118, 38, 6, C_PANEL);
  val(b, 201, y + 20, 4, pending ? C_AMBER : C_TEXT, C_PANEL, MC_DATUM, 110);
}

static void drawSetStatic() {
  tft.setTextDatum(ML_DATUM);
  tft.setTextColor(C_TEXT, C_BG);
  tft.drawString("VOLTAGE", 6, ROW_Y[0] + 19, 2);
  tft.drawString("CURRENT", 6, ROW_Y[1] + 11, 2);
  tft.drawString("LIMIT", 6, ROW_Y[1] + 27, 2);
  tft.drawString("OVP", 6, ROW_Y[2] + 19, 2);
  tft.drawString("FAST CURRENT LIMIT", 6, 163, 2);
  for (auto& b : setBtns) {
    if (b.id == B_ASSIST) drawAssistBtn(false);
    else drawBtn(b, false, b.id == B_APPLY ? 0x0320 : (b.id == B_SAVEDEF ? 0x6000 : C_BTN));
  }
  for (int r = 0; r < 3; r++) drawSetRow(r);
}

// ---- Alarms / info page -----------------------------------------------------
static void drawInfoStatic() {
  panel(4, 31, 204, 172, "WARNINGS / ALARMS");
  panel(212, 31, 104, 138, "LINK");
  for (auto& b : infoBtns) drawBtn(b, false);
}

static void updateInfo() {
  const FpStatus& s = fp.status();
  // Alarm list
  int y = 52, lines = 0;
  for (int f = 0; f < 2; f++)
    for (int bit = 0; bit < 8; bit++) {
      bool a = s.alarmBits[f] & (1 << bit), w = s.warnBits[f] & (1 << bit);
      if ((a || w) && lines < (OV_TRIP_ENABLE ? 5 : 9)) {
        char b[40];
        snprintf(b, sizeof b, "%s %s", a ? "ALM" : "WRN", Flatpack::warnName(f, bit));
        val(b, 12, y, 2, a ? C_RED : C_AMBER, C_PANEL, TL_DATUM, 190);
        y += 16; lines++;
      }
    }
  if (lines == 0) {
    const char* msg = !s.online ? "No rectifier" :
                      (s.state == FP_STATE_WARNING || s.state == FP_STATE_ALARM) ? "Reading..." : "None";
    val(msg, 12, y, 2, s.online ? C_GREEN : C_DIM, C_PANEL, TL_DATUM, 190);
    y += 16;
  }
  const int listEnd = OV_TRIP_ENABLE ? 136 : 196;
  while (y < listEnd) { tft.fillRect(10, y, 194, 16, C_PANEL); y += 16; }
#if OV_TRIP_ENABLE
  {
    char t[28];
    tft.drawFastHLine(10, 142, 194, C_EDGE);
    snprintf(t, sizeof t, "Trip %.1f V", Ovp::trip());
    val(t, 12, 150, 2, ovpShown ? C_RED : C_TEXT, C_PANEL, TL_DATUM, 104);
    snprintf(t, sizeof t, "ADC  %.1f V", Ovp::volts());
    val(t, 12, 167, 2, senseFault ? C_RED : C_TEXT, C_PANEL, TL_DATUM, 104);
    val(Ovp::calibrated() ? "calibrated" : "NOT CALIBRATED", 12, 186, 1,
        Ovp::calibrated() ? C_DIM : C_AMBER, C_PANEL, TL_DATUM, 104);
  }
#endif

  // Link stats
  char b[24];
  if (s.energyWh < 1000) snprintf(b, sizeof b, "%.0f Wh", s.energyWh);
  else snprintf(b, sizeof b, "%.2f kWh", s.energyWh / 1000.0);
  val(b, 220, 50, 2, C_TEXT, C_PANEL, TL_DATUM, 92);
  snprintf(b, sizeof b, "RX %lu", (unsigned long)s.rxFrames); val(b, 220, 66, 2, C_TEXT, C_PANEL, TL_DATUM, 92);
  snprintf(b, sizeof b, "TX %lu", (unsigned long)s.txFrames); val(b, 220, 82, 2, C_TEXT, C_PANEL, TL_DATUM, 92);
  snprintf(b, sizeof b, "ERR %lu", (unsigned long)s.txErrors); val(b, 220, 98, 2, s.txErrors ? C_AMBER : C_TEXT, C_PANEL, TL_DATUM, 92);
  snprintf(b, sizeof b, "%.2f Ah", s.chargeAh);      val(b, 220, 114, 2, C_TEXT, C_PANEL, TL_DATUM, 92);
  snprintf(b, sizeof b, "Drops %lu", (unsigned long)s.dropouts);
  val(b, 220, 130, 2, s.dropouts ? C_AMBER : C_TEXT, C_PANEL, TL_DATUM, 92);
  snprintf(b, sizeof b, "Boot %lu %s", (unsigned long)bootCount, resetReason);
  val(b, 220, 146, 1, C_DIM, C_PANEL, TL_DATUM, 92);
}

// ---- Display settings page -------------------------------------------------
static void drawDispRow(int row) {
  int y = DISP_Y[row];
  tft.fillRoundRect(142, y, 118, 38, 6, C_PANEL);
  const char* sample[3] = {"53.48", "20.0", "1070"};
  val(sample[row], 201, y + 13, 4, PALETTE[colIdx[row]].c, C_PANEL, MC_DATUM, 110);
  val(PALETTE[colIdx[row]].name, 201, y + 31, 1, C_DIM, C_PANEL, MC_DATUM, 110);
}

static void drawBrightness() {
  char b[8];
  snprintf(b, sizeof b, "%u%%", brightness);
  tft.fillRoundRect(130, 160, 40, 38, 6, C_PANEL);
  val(b, 150, 179, 2, C_TEXT, C_PANEL, MC_DATUM, 38);
}

static void drawDispStatic() {
  tft.setTextDatum(ML_DATUM);
  tft.setTextColor(C_TEXT, C_BG);
  tft.drawString("VOLTS", 6, DISP_Y[0] + 19, 2);
  tft.drawString("AMPS", 6, DISP_Y[1] + 19, 2);
  tft.drawString("WATTS", 6, DISP_Y[2] + 19, 2);
  tft.drawString("BRIGHT", 6, DISP_Y[3] + 19, 2);
  for (auto& b : dispBtns) drawBtn(b, false);
  for (int r = 0; r < 3; r++) drawDispRow(r);
  drawBrightness();
}

static void saveDisplayPrefs() {
  prefs.putUChar("cV", colIdx[0]);
  prefs.putUChar("cA", colIdx[1]);
  prefs.putUChar("cW", colIdx[2]);
  prefs.putUChar("bri", brightness);
}

static void applyBrightness() {
  tft.setBrightness((uint8_t)(brightness * 255 / 100));
}

// ---- Page management --------------------------------------------------------
static void toast(const char* msg, uint16_t c) {
  tft.fillRoundRect(40, 90, 240, 40, 8, c);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(0x0000, c);
  tft.drawString(msg, 160, 110, 2);
  toastUntil = millis() + 1200;
}

static void drawPage() {
  tft.fillRect(0, 27, 320, 178, C_BG);
  drawHeader();
  if (page == PAGE_DASH) { drawDashStatic(); updateDash(); }
  else if (page == PAGE_SET) drawSetStatic();
  else if (page == PAGE_INFO) { drawInfoStatic(); updateInfo(); }
  else drawDispStatic();
  drawNav();
}

static void applySettings() {
  fp.setTargets(editV, editI, editOvp);
  trackTrip(true);     // raise the trip point before the new voltage goes out
  editV = fp.targetV(); editI = fp.targetI(); editOvp = fp.targetOvp();
  prefs.putFloat("v", editV);
  prefs.putFloat("i", editI);
  prefs.putFloat("ovp", editOvp);
}

static void nudge(BtnId id, int mult) {
  switch (id) {
    case B_V_DN: editV -= 0.1f * mult; break;
    case B_V_UP: editV += 0.1f * mult; break;
    case B_I_DN: editI -= 0.5f * mult; break;
    case B_I_UP: editI += 0.5f * mult; break;
    case B_O_DN: editOvp -= 0.1f * mult; break;
    case B_O_UP: editOvp += 0.1f * mult; break;
    default: return;
  }
  editV = constrain(roundf(editV * 100) / 100, V_MIN, V_MAX);
  editI = constrain(roundf(editI * 10) / 10, I_MIN, I_MAX);
  // Raising the voltage drags OVP up with it so it always stays above Vset
  editOvp = constrain(roundf(editOvp * 100) / 100, editV + OVP_MARGIN, OVP_MAX);
  if (editV > OVP_MAX - OVP_MARGIN) editV = OVP_MAX - OVP_MARGIN;
  for (int r = 0; r < 3; r++) drawSetRow(r);
}

// On-screen touch calibration (same method as LovyanGFX's examples). The
// result is kept in flash so it only has to be done once.
static void runTouchCal() {
  uint16_t cal[8];
  int32_t tx, ty;
  while (tft.getTouch(&tx, &ty)) delay(20);  // wait for the finger to lift first
  tft.fillScreen(C_BG);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(C_TEXT, C_BG);
  tft.drawString("Touch the arrow tips accurately", 160, 110, 2);
  tft.setTextColor(C_DIM, C_BG);
  tft.drawString("(a stylus helps)", 160, 130, 2);
  tft.calibrateTouch(cal, C_TEXT, C_BG, 15);
  tft.setTouchCalibrate(cal);
  prefs.putBytes("tcal", cal, sizeof cal);
}

static void onPress(BtnId id, int mult) {
  switch (id) {
    case B_NAV_DASH: page = PAGE_DASH; drawPage(); break;
    case B_NAV_SET:
      editV = fp.targetV(); editI = fp.targetI(); editOvp = fp.targetOvp();
      page = PAGE_SET; drawPage(); break;
    case B_NAV_INFO: page = PAGE_INFO; drawPage(); break;
    case B_NAV_DISP: page = PAGE_DISP; drawPage(); break;
    case B_CV_DN: case B_CV_UP: case B_CA_DN: case B_CA_UP: case B_CW_DN: case B_CW_UP: {
      int row = (id - B_CV_DN) / 2;
      int dir = ((id - B_CV_DN) % 2) ? 1 : -1;
      colIdx[row] = (colIdx[row] + N_PALETTE + dir) % N_PALETTE;
      saveDisplayPrefs();
      drawDispRow(row);
      break;
    }
    case B_BR_DN: case B_BR_UP: {
      int v = brightness + (id == B_BR_UP ? 10 : -10);
      brightness = (uint8_t)constrain(v, 10, 100);   // never fully dark
      applyBrightness();
      saveDisplayPrefs();
      drawBrightness();
      break;
    }
    case B_ASSIST:
      fp.setAssist(!fp.assist());
      prefs.putUChar("ccA", fp.assist() ? 1 : 0);
      drawAssistBtn(true);
      break;
    case B_APPLY:
      applySettings();
      toast("Applied", C_GREEN);
      break;
    case B_SAVEDEF:
      if (saveDefArmedMs && millis() - saveDefArmedMs < 3000) {
        fp.saveDefaultVoltage(editV);
        saveDefArmedMs = 0;
        toast("Default voltage stored in PSU", C_AMBER);
      } else {
        saveDefArmedMs = millis();
        toast("Tap again to store default V", C_AMBER);
      }
      break;
    case B_RST_E: fp.resetEnergy(); updateInfo(); break;
    case B_OUTPUT:
      if (outputOn) {                       // OFF is immediate
        setOutput(false); outputArmedMs = 0;
        Serial.println("[OUT] output OFF");
      } else if (ovpShown) {
        ovpShown = false; outputArmedMs = 0;  // first tap after a trip just clears it
      } else if (outputArmedMs && millis() - outputArmedMs < 3000) {
        outputArmedMs = 0;
        if (OV_TRIP_ENABLE && senseFault) {
          toast("OVP sense fault: check divider", C_RED);
        } else if (OV_TRIP_ENABLE && Ovp::volts() > tripWanted()) {
          toast("Voltage above trip point", C_RED);
        } else {
          Ovp::setTrip(tripWanted());
          setOutput(true);
          Serial.println("[OUT] output ON");
        }
      } else {
        outputArmedMs = millis();            // first tap only arms it
      }
      drawOutputBtn(true);
      break;
    case B_CALADC: {
      const FpStatus& s = fp.status();
      float ref = s.vOut + VOUT_DISPLAY_OFFSET;
      if (!s.online || ref < 40.0f) { toast("Needs PSU online, over 40 V", C_AMBER); break; }
      if (Ovp::calibrate(ref)) {
        prefs.putFloat("adcK", Ovp::scale());
        senseFault = false;
        char t[32]; snprintf(t, sizeof t, "ADC calibrated at %.2f V", ref);
        toast(t, C_GREEN);
      } else {
        toast("ADC reading wrong: check divider", C_RED);
      }
      break;
    }
    case B_TCAL: runTouchCal(); drawPage(); break;
    default: nudge(id, mult); break;
  }
}

// ---- Touch ------------------------------------------------------------------
static bool readTouch(int& x, int& y) {
  int32_t tx, ty;
  if (!tft.getTouch(&tx, &ty)) return false;
  x = constrain((int)tx, 0, 319);
  y = constrain((int)ty, 0, 239);
  return true;
}

static const Btn* hitTest(int x, int y) {
  auto in = [&](const Btn& b) { return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h; };
  for (auto& b : navBtns) if (in(b)) return &b;
  if (page == PAGE_SET) for (auto& b : setBtns) if (in(b)) return &b;
  if (page == PAGE_DASH && HAVE_OUTPUT_SWITCH) for (auto& b : dashBtns) if (in(b)) return &b;
  if (page == PAGE_INFO) for (auto& b : infoBtns) if (in(b)) return &b;
  if (page == PAGE_DISP) for (auto& b : dispBtns) if (in(b)) return &b;
  return nullptr;
}

static void handleTouch() {
  static const Btn* held = nullptr;
  static bool waitRelease = false;   // after a page change, ignore the finger until lifted
  static uint32_t pressStart = 0, lastRepeat = 0, lastSeen = 0;
  int x, y;
  uint32_t now = millis();
  if (readTouch(x, y)) {
    lastSeen = now;
    if (waitRelease) return;
    if (!held) {
      const Btn* b = hitTest(x, y);
      if (!b) return;
      if (b->id <= B_NAV_DISP) { onPress(b->id, 1); waitRelease = true; return; }
      held = b;
      pressStart = lastRepeat = now;
      drawBtn(*held, true);
      onPress(held->id, 1);
    } else if (held->repeat && now - pressStart > 450) {
      uint32_t heldFor = now - pressStart;
      if (now - lastRepeat > (heldFor > 2500 ? 60u : 130u)) {
        lastRepeat = now;
        onPress(held->id, heldFor > 2500 ? 5 : 1);
      }
    }
  } else if (now - lastSeen > 80) {
    waitRelease = false;
    if (held) {
      if (!toastUntil) {
        if (held->id == B_ASSIST) drawAssistBtn(false);
        else if (held->id == B_OUTPUT) drawOutputBtn(false);
        else {
          uint16_t fill = held->id == B_APPLY ? 0x0320 : (held->id == B_SAVEDEF ? 0x6000 : C_BTN);
          drawBtn(*held, false, fill);
        }
      }
      held = nullptr;
    }
  }
}

// ---- LED --------------------------------------------------------------------
static void setLed(uint8_t state) {
  bool r = false, g = false, b = false;
  switch (state) {
    case FP_STATE_NORMAL:  g = true; break;
    case FP_STATE_WALKIN:  g = b = true; break;
    case FP_STATE_WARNING: r = g = true; break;
    case FP_STATE_ALARM:   r = true; break;
    default:               b = true; break;
  }
  digitalWrite(CYD_LED_R, !r);  // active low
  digitalWrite(CYD_LED_G, !g);
#if OUTPUT_SWITCH_PIN != CYD_LED_B
  digitalWrite(CYD_LED_B, !b);
#else
  (void)b;   // blue LED pin is the output switch
#endif
}

// ---- Arduino ----------------------------------------------------------------
void setup() {
#if OUTPUT_SWITCH_PIN >= 0
  // Output switch OFF before anything else (level set before enabling the driver)
  writeOutputPin(false);
  pinMode(OUTPUT_SWITCH_PIN, OUTPUT);
  writeOutputPin(false);
#endif

  Serial.begin(115200);
  Serial.println("\nFlatpack2 CYD controller, firmware " FW_VERSION " (" FW_DATE ")");
  pinMode(CYD_LED_R, OUTPUT); pinMode(CYD_LED_G, OUTPUT);
#if OUTPUT_SWITCH_PIN != CYD_LED_B
  pinMode(CYD_LED_B, OUTPUT);
#endif
  setLed(FP_STATE_OFFLINE);

  tft.init();
  tft.setRotation(SCREEN_ROTATION);
  tft.fillScreen(C_BG);

  prefs.begin("fp2", false);
  bootCount = prefs.getUInt("boots", 0) + 1;
  prefs.putUInt("boots", bootCount);
#if OV_TRIP_ENABLE
  { float k = prefs.getFloat("adcK", 0); if (k > 0) Ovp::setScale(k); }
  Ovp::setTrip(OV_TRIP_MAX);
  Ovp::begin();                       // trip task runs from here; armed only when ON
#endif
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON:  resetReason = "power"; break;
    case ESP_RST_BROWNOUT: resetReason = "BROWNOUT"; break;
    case ESP_RST_PANIC:    resetReason = "CRASH"; break;
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:      resetReason = "WATCHDOG"; break;
    case ESP_RST_SW:       resetReason = "software"; break;
    case ESP_RST_EXT:      resetReason = "reset btn"; break;
    default:               resetReason = "other"; break;
  }
  Serial.printf("Boot #%lu, reset reason: %s\n", (unsigned long)bootCount, resetReason);
  colIdx[0] = prefs.getUChar("cV", 0) % N_PALETTE;
  colIdx[1] = prefs.getUChar("cA", 1) % N_PALETTE;
  colIdx[2] = prefs.getUChar("cW", 2) % N_PALETTE;
  brightness = constrain(prefs.getUChar("bri", 100), 10, 100);
  fp.setAssist(prefs.getUChar("ccA", CC_ASSIST_DEFAULT) != 0);
  applyBrightness();

  // Touch calibration: load it from flash, or run it on first boot, or when a
  // finger is held on the screen at power-up (escape hatch for a bad one).
  uint16_t cal[8];
  int32_t tx, ty;
  delay(300);
  bool held = tft.getTouch(&tx, &ty);
  if (!held && prefs.getBytesLength("tcal") == sizeof cal) {
    prefs.getBytes("tcal", cal, sizeof cal);
    tft.setTouchCalibrate(cal);
  } else {
    if (held) {
      tft.setTextDatum(MC_DATUM);
      tft.setTextColor(C_TEXT, C_BG);
      tft.drawString("Release to calibrate touch", 160, 120, 2);
      while (tft.getTouch(&tx, &ty)) delay(20);
    }
    runTouchCal();
  }
  float v = prefs.getFloat("v", V_DEFAULT);
  float i = prefs.getFloat("i", I_DEFAULT);
  float o = prefs.getFloat("ovp", OVP_DEFAULT);
  fp.setTargets(v, i, o);
  editV = fp.targetV(); editI = fp.targetI(); editOvp = fp.targetOvp();
  trackTrip(true);

  if (!fp.begin(CAN_TX_PIN, CAN_RX_PIN)) Serial.println("[CAN] driver start FAILED");
  else Serial.printf("[CAN] 125 kbit/s on TX=%d RX=%d\n", CAN_TX_PIN, CAN_RX_PIN);

  drawPage();
}

void loop() {
  fp.poll();
  handleTouch();

  static uint32_t lastUi = 0, lastLog = 0;
  static uint8_t lastState = 0xFF;
  static uint16_t lastFlags = 0xFFFF;
  static String lastSerial;
  static bool lastBusOff = false;
  uint32_t now = millis();

  if (toastUntil && now > toastUntil) { toastUntil = 0; drawPage(); }

#if OV_TRIP_ENABLE
  // The trip task has already switched the pin off; catch up the UI.
  if (outputOn && Ovp::tripped()) {
    outputOn = false; ovpShown = true;
    Ovp::arm(false);
    Serial.printf("[OVP] TRIP at %.2f V (trip point %.2f V)\n", Ovp::trippedAt(), Ovp::trip());
    char t[32]; snprintf(t, sizeof t, "OVP TRIP at %.1f V", Ovp::trippedAt());
    toast(t, C_RED);
  }
  trackTrip(false);
  checkSense();
#endif

  if (now - lastUi > 250 && !toastUntil) {
    lastUi = now;
    const FpStatus& s = fp.status();
    String sn = fp.serialString();
    uint16_t flags = (uint16_t)(s.warnBits[0] ^ (s.warnBits[1] << 8) ^ s.alarmBits[0] ^ (s.alarmBits[1] << 4));
    if (s.state != lastState || sn != lastSerial || s.busOff != lastBusOff || flags != lastFlags) {
      lastState = s.state; lastSerial = sn; lastBusOff = s.busOff; lastFlags = flags;
      drawHeader();
      setLed(s.state);
    }
    if (page == PAGE_DASH) updateDash();
    else if (page == PAGE_INFO) updateInfo();
  }

  if (now - lastLog > 2000) {
    lastLog = now;
    const FpStatus& s = fp.status();
    Serial.printf("[FP] %s  %.2fV %.1fA(raw %.1f) %.0fW  in %uV  T %d/%d C  set %.2fV %.1fA ovp %.2fV  rx %lu tx %lu err %lu\n",
                  Flatpack::stateName(s.state), s.vOut, s.iOut, s.iOutRaw, s.vOut * s.iOut, s.vIn, s.tIntake, s.tOutlet,
                  fp.targetV(), fp.targetI(), fp.targetOvp(),
                  (unsigned long)s.rxFrames, (unsigned long)s.txFrames, (unsigned long)s.txErrors);
  }
}
