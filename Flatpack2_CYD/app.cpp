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
#include <TFT_eSPI.h>
#include <XPT2046_Touchscreen.h>
#include <Preferences.h>
#include "config.h"

#if defined(ARDUINO) && !defined(USER_SETUP_LOADED) && !defined(CYD_TFT_SETUP)
#error "TFT_eSPI is not configured for the CYD. Copy arduino/TFT_eSPI_User_Setup.h over libraries/TFT_eSPI/User_Setup.h - see arduino/README_ARDUINO.md"
#endif
#include "flatpack.h"

TFT_eSPI tft;
SPIClass touchSpi(VSPI);
XPT2046_Touchscreen ts(XPT_CS, XPT_IRQ);
Preferences prefs;
Flatpack fp;

// ---- Colours (RGB565) -------------------------------------------------------
#define C_BG      0x0862   // near-black navy
#define C_PANEL   0x18E4
#define C_EDGE    0x3186
#define C_TEXT    TFT_WHITE
#define C_DIM     0x8C51
#define C_VOLT    0x07FF   // cyan
#define C_AMP     0xFFE0   // yellow
#define C_WATT    0x07E0   // green
#define C_AMBER   0xFD20
#define C_RED     0xF8A2
#define C_BLUE    0x3A7F
#define C_BTN     0x2A0B
#define C_BTN_DN  0x4B5F

enum Page { PAGE_DASH, PAGE_SET, PAGE_INFO };
static Page page = PAGE_DASH;

// ---- Buttons ----------------------------------------------------------------
enum BtnId {
  B_NAV_DASH, B_NAV_SET, B_NAV_INFO,
  B_V_DN, B_V_UP, B_I_DN, B_I_UP, B_O_DN, B_O_UP, B_APPLY, B_SAVEDEF,
  B_RST_E,
};
struct Btn { int16_t x, y, w, h; const char* label; BtnId id; bool repeat; };

static const Btn navBtns[] = {
  {2, 208, 104, 30, "STATUS", B_NAV_DASH, false},
  {108, 208, 104, 30, "SETTINGS", B_NAV_SET, false},
  {214, 208, 104, 30, "ALARMS", B_NAV_INFO, false},
};
static const int ROW_Y[3] = {32, 80, 128};
static const Btn setBtns[] = {
  {88, 32, 52, 42, "-", B_V_DN, true},  {262, 32, 52, 42, "+", B_V_UP, true},
  {88, 80, 52, 42, "-", B_I_DN, true},  {262, 80, 52, 42, "+", B_I_UP, true},
  {88, 128, 52, 42, "-", B_O_DN, true}, {262, 128, 52, 42, "+", B_O_UP, true},
  {6, 175, 150, 30, "APPLY", B_APPLY, false},
  {164, 175, 150, 30, "SAVE AS PSU DEFAULT", B_SAVEDEF, false},
};
static const Btn infoBtns[] = {
  {214, 172, 102, 32, "RESET kWh", B_RST_E, false},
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
    case FP_STATE_NORMAL:  return C_WATT;
    case FP_STATE_WALKIN:  return C_VOLT;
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
  tft.fillRoundRect(228, 4, 88, 19, 9, c);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_BLACK, c);
  tft.drawString(Flatpack::stateName(s.state), 272, 14, 2);
}

static void drawNav() {
  tft.fillRect(0, 205, 320, 35, C_BG);
  for (auto& b : navBtns) drawBtn(b, false, (b.id == (BtnId)page) ? C_EDGE : C_BTN);
}

// ---- Status page ------------------------------------------------------------
static void drawDashStatic() {
  panel(4, 31, 154, 78, "OUTPUT VOLTS");
  panel(162, 31, 154, 78, "OUTPUT AMPS");
  panel(4, 113, 154, 89, "OUTPUT WATTS");
  panel(162, 113, 154, 89, nullptr);
  const char* lbl[4] = {"Mains", "Intake", "Outlet", "Energy"};
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(C_DIM, C_PANEL);
  for (int i = 0; i < 4; i++) tft.drawString(lbl[i], 170, 119 + i * 20, 2);
}

static void updateDash() {
  const FpStatus& s = fp.status();
  char b[24];
  bool on = s.online;
  if (on) snprintf(b, sizeof b, "%.2f", s.vOut); else strcpy(b, "--.--");
  val(b, 150, 54, 7, C_VOLT, C_PANEL, TR_DATUM, 140);
  if (on) snprintf(b, sizeof b, "%.1f", s.iOut); else strcpy(b, "--.-");
  val(b, 308, 54, 7, C_AMP, C_PANEL, TR_DATUM, 140);
  float w = s.vOut * s.iOut;
  if (on) snprintf(b, sizeof b, "%d", (int)lroundf(w)); else strcpy(b, "----");
  val(b, 150, 136, 7, C_WATT, C_PANEL, TR_DATUM, 140);

  // Constant-current indicator on the amps tile
  bool inLimit = on && s.iOut >= fp.targetI() - 0.3f;
  val(inLimit ? "LIMIT" : "", 308, 36, 2, C_AMBER, C_PANEL, TR_DATUM, 44);

  snprintf(b, sizeof b, "Set %.2fV  %.1fA", fp.targetV(), fp.targetI());
  val(b, 12, 186, 2, C_DIM, C_PANEL, TL_DATUM, 140);

  if (on) snprintf(b, sizeof b, "%u V~", s.vIn); else strcpy(b, "--");
  val(b, 308, 119, 2, C_TEXT, C_PANEL, TR_DATUM, 80);
  if (on) snprintf(b, sizeof b, "%d C", s.tIntake); else strcpy(b, "--");
  val(b, 308, 139, 2, C_TEXT, C_PANEL, TR_DATUM, 80);
  if (on) snprintf(b, sizeof b, "%d C", s.tOutlet); else strcpy(b, "--");
  val(b, 308, 159, 2, s.tOutlet >= 70 ? C_AMBER : C_TEXT, C_PANEL, TR_DATUM, 80);
  if (s.energyWh < 1000) snprintf(b, sizeof b, "%.0f Wh", s.energyWh);
  else snprintf(b, sizeof b, "%.2f kWh", s.energyWh / 1000.0);
  val(b, 308, 179, 2, C_TEXT, C_PANEL, TR_DATUM, 80);
}

// ---- Settings page ----------------------------------------------------------
static void drawSetRow(int row) {
  float v[3] = {editV, editI, editOvp};
  float applied[3] = {fp.targetV(), fp.targetI(), fp.targetOvp()};
  int y = ROW_Y[row];
  char b[16];
  if (row == 1) snprintf(b, sizeof b, "%.1f A", v[row]);
  else snprintf(b, sizeof b, "%.2f V", v[row]);
  bool pending = fabsf(v[row] - applied[row]) > 0.001f;
  tft.fillRoundRect(142, y, 118, 42, 6, C_PANEL);
  val(b, 201, y + 22, 4, pending ? C_AMBER : C_TEXT, C_PANEL, MC_DATUM, 110);
}

static void drawSetStatic() {
  tft.setTextDatum(ML_DATUM);
  tft.setTextColor(C_TEXT, C_BG);
  tft.drawString("VOLTAGE", 6, ROW_Y[0] + 21, 2);
  tft.drawString("CURRENT", 6, ROW_Y[1] + 13, 2);
  tft.drawString("LIMIT", 6, ROW_Y[1] + 29, 2);
  tft.drawString("OVP", 6, ROW_Y[2] + 21, 2);
  for (auto& b : setBtns) drawBtn(b, false, b.id == B_APPLY ? 0x0320 : (b.id == B_SAVEDEF ? 0x6000 : C_BTN));
  for (int r = 0; r < 3; r++) drawSetRow(r);
}

// ---- Alarms / info page -----------------------------------------------------
static void drawInfoStatic() {
  panel(4, 31, 204, 172, "WARNINGS / ALARMS");
  panel(212, 31, 104, 138, "LINK");
  drawBtn(infoBtns[0], false);
}

static void updateInfo() {
  const FpStatus& s = fp.status();
  // Alarm list
  int y = 52, lines = 0;
  for (int f = 0; f < 2; f++)
    for (int bit = 0; bit < 8; bit++) {
      bool a = s.alarmBits[f] & (1 << bit), w = s.warnBits[f] & (1 << bit);
      if ((a || w) && lines < 9) {
        char b[40];
        snprintf(b, sizeof b, "%s %s", a ? "ALM" : "WRN", Flatpack::warnName(f, bit));
        val(b, 12, y, 2, a ? C_RED : C_AMBER, C_PANEL, TL_DATUM, 190);
        y += 16; lines++;
      }
    }
  if (lines == 0) {
    const char* msg = !s.online ? "No rectifier" :
                      (s.state == FP_STATE_WARNING || s.state == FP_STATE_ALARM) ? "Reading..." : "None";
    val(msg, 12, y, 2, s.online ? C_WATT : C_DIM, C_PANEL, TL_DATUM, 190);
    y += 16;
  }
  while (y < 196) { tft.fillRect(10, y, 194, 16, C_PANEL); y += 16; }

  // Link stats
  char b[24];
  snprintf(b, sizeof b, "ID %u", s.psuId);           val(b, 220, 52, 2, C_TEXT, C_PANEL, TL_DATUM, 92);
  snprintf(b, sizeof b, "RX %lu", (unsigned long)s.rxFrames); val(b, 220, 70, 2, C_TEXT, C_PANEL, TL_DATUM, 92);
  snprintf(b, sizeof b, "TX %lu", (unsigned long)s.txFrames); val(b, 220, 88, 2, C_TEXT, C_PANEL, TL_DATUM, 92);
  snprintf(b, sizeof b, "ERR %lu", (unsigned long)s.txErrors); val(b, 220, 106, 2, s.txErrors ? C_AMBER : C_TEXT, C_PANEL, TL_DATUM, 92);
  snprintf(b, sizeof b, "%.2f Ah", s.chargeAh);      val(b, 220, 124, 2, C_TEXT, C_PANEL, TL_DATUM, 92);
  snprintf(b, sizeof b, "OVP %.1fV", fp.targetOvp()); val(b, 220, 142, 2, C_DIM, C_PANEL, TL_DATUM, 92);
}

// ---- Page management --------------------------------------------------------
static void toast(const char* msg, uint16_t c) {
  tft.fillRoundRect(40, 90, 240, 40, 8, c);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_BLACK, c);
  tft.drawString(msg, 160, 110, 2);
  toastUntil = millis() + 1200;
}

static void drawPage() {
  tft.fillRect(0, 27, 320, 178, C_BG);
  drawHeader();
  if (page == PAGE_DASH) { drawDashStatic(); updateDash(); }
  else if (page == PAGE_SET) drawSetStatic();
  else { drawInfoStatic(); updateInfo(); }
  drawNav();
}

static void applySettings() {
  fp.setTargets(editV, editI, editOvp);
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

static void onPress(BtnId id, int mult) {
  switch (id) {
    case B_NAV_DASH: page = PAGE_DASH; drawPage(); break;
    case B_NAV_SET:
      editV = fp.targetV(); editI = fp.targetI(); editOvp = fp.targetOvp();
      page = PAGE_SET; drawPage(); break;
    case B_NAV_INFO: page = PAGE_INFO; drawPage(); break;
    case B_APPLY:
      applySettings();
      toast("Applied", C_WATT);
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
    default: nudge(id, mult); break;
  }
}

// ---- Touch ------------------------------------------------------------------
static bool readTouch(int& x, int& y) {
  if (!ts.touched()) return false;
  TS_Point p = ts.getPoint();
  if (p.z < 200) return false;
  int rx = p.x, ry = p.y;
#if TOUCH_SWAP_XY
  std::swap(rx, ry);
#endif
  x = map(rx, TOUCH_X_MIN, TOUCH_X_MAX, 0, 320);
  y = map(ry, TOUCH_Y_MIN, TOUCH_Y_MAX, 0, 240);
#if TOUCH_INVERT_X
  x = 320 - x;
#endif
#if TOUCH_INVERT_Y
  y = 240 - y;
#endif
  x = constrain(x, 0, 319);
  y = constrain(y, 0, 239);
  static uint32_t lastLog = 0;
  if (millis() - lastLog > 300) { lastLog = millis(); Serial.printf("touch raw %d,%d -> %d,%d\n", p.x, p.y, x, y); }
  return true;
}

static const Btn* hitTest(int x, int y) {
  auto in = [&](const Btn& b) { return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h; };
  for (auto& b : navBtns) if (in(b)) return &b;
  if (page == PAGE_SET) for (auto& b : setBtns) if (in(b)) return &b;
  if (page == PAGE_INFO) for (auto& b : infoBtns) if (in(b)) return &b;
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
      if (b->id <= B_NAV_INFO) { onPress(b->id, 1); waitRelease = true; return; }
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
        uint16_t fill = held->id == B_APPLY ? 0x0320 : (held->id == B_SAVEDEF ? 0x6000 : C_BTN);
        drawBtn(*held, false, fill);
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
  digitalWrite(CYD_LED_B, !b);
}

// ---- Arduino ----------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  Serial.println("\nFlatpack2 CYD controller");
  pinMode(CYD_LED_R, OUTPUT); pinMode(CYD_LED_G, OUTPUT); pinMode(CYD_LED_B, OUTPUT);
  setLed(FP_STATE_OFFLINE);

  tft.init();
  tft.setRotation(SCREEN_ROTATION);
#if CYD_2USB_BOARD
  tft.invertDisplay(true);
#endif
  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, TFT_BACKLIGHT_ON);
  tft.fillScreen(C_BG);

  touchSpi.begin(XPT_CLK, XPT_MISO, XPT_MOSI, XPT_CS);
  ts.begin(touchSpi);
  ts.setRotation(SCREEN_ROTATION);

  prefs.begin("fp2", false);
  float v = prefs.getFloat("v", V_DEFAULT);
  float i = prefs.getFloat("i", I_DEFAULT);
  float o = prefs.getFloat("ovp", OVP_DEFAULT);
  fp.setTargets(v, i, o);
  editV = fp.targetV(); editI = fp.targetI(); editOvp = fp.targetOvp();

  if (!fp.begin(CAN_TX_PIN, CAN_RX_PIN)) Serial.println("[CAN] driver start FAILED");
  else Serial.printf("[CAN] 125 kbit/s on TX=%d RX=%d\n", CAN_TX_PIN, CAN_RX_PIN);

  drawPage();
}

void loop() {
  fp.poll();
  handleTouch();

  static uint32_t lastUi = 0, lastLog = 0;
  static uint8_t lastState = 0xFF;
  static String lastSerial;
  static bool lastBusOff = false;
  uint32_t now = millis();

  if (toastUntil && now > toastUntil) { toastUntil = 0; drawPage(); }

  if (now - lastUi > 250 && !toastUntil) {
    lastUi = now;
    const FpStatus& s = fp.status();
    String sn = fp.serialString();
    if (s.state != lastState || sn != lastSerial || s.busOff != lastBusOff) {
      lastState = s.state; lastSerial = sn; lastBusOff = s.busOff;
      drawHeader();
      setLed(s.state);
    }
    if (page == PAGE_DASH) updateDash();
    else if (page == PAGE_INFO) updateInfo();
  }

  if (now - lastLog > 2000) {
    lastLog = now;
    const FpStatus& s = fp.status();
    Serial.printf("[FP] %s  %.2fV %.1fA %.0fW  in %uV  T %d/%d C  set %.2fV %.1fA ovp %.2fV  rx %lu tx %lu err %lu\n",
                  Flatpack::stateName(s.state), s.vOut, s.iOut, s.vOut * s.iOut, s.vIn, s.tIntake, s.tOutlet,
                  fp.targetV(), fp.targetI(), fp.targetOvp(),
                  (unsigned long)s.rxFrames, (unsigned long)s.txFrames, (unsigned long)s.txErrors);
  }
}
