// Eltek Flatpack2 CAN protocol driver for the ESP32 TWAI controller.
//
// Protocol references (community reverse engineering, not an official Eltek spec):
//   * https://github.com/the6p4c/Flatpack2/blob/master/Protocol.md
//   * endless-sphere.com "Ultra Compact 1800W charger + Eltek programming" thread
//   * forum.arduino.cc "Eltek Flatpack2 CAN"
//
// Bus: 125 kbit/s, 29-bit extended IDs. CAN ground MUST be tied to the
// rectifier's negative output (DC-) - the bus is referenced to it.

#include "flatpack.h"
#include "config.h"
#include "driver/twai.h"

static inline uint16_t le16(const uint8_t* p) { return (uint16_t)p[0] | ((uint16_t)p[1] << 8); }
static inline void put16(uint8_t* p, uint16_t v) { p[0] = v & 0xFF; p[1] = v >> 8; }

bool Flatpack::begin(int txPin, int rxPin) {
  twai_general_config_t g = TWAI_GENERAL_CONFIG_DEFAULT((gpio_num_t)txPin, (gpio_num_t)rxPin, TWAI_MODE_NORMAL);
  g.rx_queue_len = 32;
  g.tx_queue_len = 8;
  twai_timing_config_t t = TWAI_TIMING_CONFIG_125KBITS();
  twai_filter_config_t f = TWAI_FILTER_CONFIG_ACCEPT_ALL();
  if (twai_driver_install(&g, &t, &f) != ESP_OK) return false;
  if (twai_start() != ESP_OK) return false;

  // Optional fixed serial from config.h (12 decimal digits -> 6 BCD bytes)
  const char* fs = PSU_FIXED_SERIAL;
  if (strlen(fs) == 12) {
    uint8_t s[6];
    for (int i = 0; i < 6; i++) s[i] = ((fs[2 * i] - '0') << 4) | (fs[2 * i + 1] - '0');
    setSerial(s);
  }
  lastEnergyMs_ = millis();
  return true;
}

void Flatpack::setSerial(const uint8_t* s) {
  bool changed = !st_.haveSerial || memcmp(st_.serial, s, 6) != 0;
  memcpy(st_.serial, s, 6);
  st_.haveSerial = true;
  if (changed) {
    Serial.printf("[FP] rectifier serial %s\n", serialString().c_str());
    lastRefresh_ = 0;  // log in immediately
  }
}

String Flatpack::serialString() const {
  if (!st_.haveSerial) return String("----");
  char buf[13];
  for (int i = 0; i < 6; i++) sprintf(buf + 2 * i, "%02X", st_.serial[i]);
  return String(buf);
}

void Flatpack::setTargets(float v, float a, float ovp) {
  v = constrain(v, V_MIN, V_MAX);
  a = constrain(a, I_MIN, I_MAX);
  ovp = constrain(ovp, v + OVP_MARGIN, OVP_MAX);
  tgtV_ = v; tgtI_ = a; tgtOvp_ = ovp;
  cmdV_ = v;   // start from the new setpoint; the assist pulls it down again if needed
  targetsValid_ = true;
  targetsDirty_ = true;
}

bool Flatpack::send(uint32_t id, const uint8_t* d, uint8_t len) {
  twai_message_t m = {};
  m.extd = 1;
  m.identifier = id;
  m.data_length_code = len;
  memcpy(m.data, d, len);
  if (twai_transmit(&m, pdMS_TO_TICKS(20)) == ESP_OK) { st_.txFrames++; return true; }
  st_.txErrors++;
  return false;
}

// (TX) 0x050048XX, XX = ID*4. Payload: 6-byte serial, 0x00, 0x00.
void Flatpack::sendLogin() {
  uint8_t d[8] = {0};
  memcpy(d, st_.serial, 6);
  send(0x05004800UL | ((uint32_t)PSU_LOGIN_ID << 2), d, 8);
}

// (TX) 0x05FF4004 (short walk-in) / 0x05FF4005 (long walk-in), broadcast to
// logged-in rectifiers: [Imax dA][Vset cV][Vset cV][OVP cV], all little endian.
void Flatpack::sendSetpoints() {
  if (!targetsValid_) return;
  uint8_t d[8];
  put16(d + 0, (uint16_t)lroundf(tgtI_ * 10.0f));
  put16(d + 2, (uint16_t)lroundf(cmdV_ * 100.0f));
  put16(d + 4, (uint16_t)lroundf(cmdV_ * 100.0f));
  put16(d + 6, (uint16_t)lroundf(tgtOvp_ * 100.0f));
  send(FP_WALKIN_LONG ? 0x05FF4005UL : 0x05FF4004UL, d, 8);
}

// (TX) 0x05XXBFFC: 0x08, 0x04 = warnings / 0x08 = alarms, 0x00
void Flatpack::sendAlarmRequest(bool alarms) {
  uint8_t id = st_.psuId ? st_.psuId : PSU_LOGIN_ID;
  uint8_t d[3] = {0x08, (uint8_t)(alarms ? 0x08 : 0x04), 0x00};
  send(0x0500BFFCUL | ((uint32_t)id << 16), d, 3);
}

// (TX) 0x05XX9C00: 0x29 0x15 0x00 [V cV LE]. Stored in the rectifier and used
// whenever it is not logged in (i.e. stand-alone). Takes effect at logout.
void Flatpack::saveDefaultVoltage(float v) {
  v = constrain(v, V_MIN, V_MAX);
  uint8_t id = st_.psuId ? st_.psuId : PSU_LOGIN_ID;
  uint8_t d[5] = {0x29, 0x15, 0x00, 0, 0};
  put16(d + 3, (uint16_t)lroundf(v * 100.0f));
  send(0x05009C00UL | ((uint32_t)id << 16), d, 5);
  Serial.printf("[FP] default voltage %.2f V sent\n", v);
}

void Flatpack::handleFrame(uint32_t id, const uint8_t* d, uint8_t len) {
  st_.rxFrames++;
  if ((id >> 24) != 0x05) return;
  const uint8_t mid = (id >> 16) & 0xFF;
  const uint16_t low = id & 0xFFFF;

  // (RX) Status 0x05XX40YY: [Tin][I dA LE][Vout cV LE][Vin V LE][Tout]
  if ((low & 0xFF00) == 0x4000 && mid != 0x00 && mid != 0xFF && len >= 8) {
    st_.psuId = mid;
    st_.state = id & 0xFF;
    st_.tIntake = (int8_t)d[0];
    st_.iOutRaw = le16(d + 1) / 10.0f;
    // Calibration: the rectifier reads low. The offset is only added when it
    // reports some current, so no load still shows 0.0 A.
    st_.iOut = (st_.iOutRaw > 0.05f) ? st_.iOutRaw + IOUT_OFFSET : 0.0f;
    st_.vOut = le16(d + 3) / 100.0f;
    st_.vIn = le16(d + 5);
    st_.tOutlet = (int8_t)d[7];
    st_.lastStatusMs = millis();
    newStatus_ = true;
    st_.online = true;
    if (st_.state == FP_STATE_NORMAL || st_.state == FP_STATE_WALKIN) {
      memset(st_.warnBits, 0, 2);
      memset(st_.alarmBits, 0, 2);
    }
    return;
  }

  // (RX) Login request 0x05XX4400: [serial x6][0][0] - rectifier wants a login
  if (low == 0x4400 && len >= 6) {
    setSerial(d);
    if (!st_.online) lastRefresh_ = 0;
    return;
  }

  // (RX) Alarm/warning info 0x05XXBFFC: 0x0E, sel, 0x00, bits1, bits2
  if (low == 0xBFFC && len >= 5 && d[0] == 0x0E) {
    if (d[1] == 0x04) { st_.warnBits[0] = d[3]; st_.warnBits[1] = d[4]; }
    else if (d[1] == 0x08) { st_.alarmBits[0] = d[3]; st_.alarmBits[1] = d[4]; }
    return;
  }

  // (RX) Bus introduction 0x0500XXXX: 0x1B, [serial x6], 0x00
  if (mid == 0x00 && len >= 7 && d[0] == 0x1B) {
    if (!st_.haveSerial) setSerial(d + 1);
    return;
  }
}

void Flatpack::poll() {
  twai_message_t m;
  while (twai_receive(&m, 0) == ESP_OK) {
    if (m.extd && !m.rtr) handleFrame(m.identifier, m.data, m.data_length_code);
  }

  // Read the clock only AFTER handling frames: handleFrame() stamps
  // lastStatusMs with millis(), and if that were later than 'now' the unsigned
  // subtraction below would wrap to a huge value and falsely mark the
  // rectifier offline (the "flash to OFFLINE" bug).
  const uint32_t now = millis();

  // Bus health / recovery (e.g. transceiver unplugged, missing DC- reference)
  if (now - lastBusCheck_ > 500) {
    lastBusCheck_ = now;
    twai_status_info_t si;
    if (twai_get_status_info(&si) == ESP_OK) {
      st_.busOff = (si.state == TWAI_STATE_BUS_OFF);
      if (si.state == TWAI_STATE_BUS_OFF) twai_initiate_recovery();
      else if (si.state == TWAI_STATE_STOPPED) twai_start();
    }
  }

  if (st_.online && now - st_.lastStatusMs > STATUS_TIMEOUT_MS) {
    st_.online = false;
    st_.dropouts++;
    Serial.println("[FP] status frames stopped - rectifier marked offline");
    st_.state = FP_STATE_OFFLINE;
  }

  // Login + setpoints, periodically and immediately after a change
  if (st_.haveSerial && (lastRefresh_ == 0 || now - lastRefresh_ >= FP_REFRESH_MS || targetsDirty_)) {
    lastRefresh_ = now ? now : 1;
    sendLogin();
    sendSetpoints();
    targetsDirty_ = false;
    cmdDirty_ = false;
  }

  // CC assist runs once per status frame (about 5 per second)
  if (newStatus_) {
    newStatus_ = false;
    runAssist();
  }
  if (cmdDirty_ && st_.haveSerial) {
    cmdDirty_ = false;
    sendSetpoints();
  }

  // Ask for warning / alarm details while the rectifier flags one
  if (st_.online && (st_.state == FP_STATE_WARNING || st_.state == FP_STATE_ALARM) &&
      now - lastAlarmReq_ > 1000) {
    lastAlarmReq_ = now;
    alarmReqToggle_ = !alarmReqToggle_;
    sendAlarmRequest(alarmReqToggle_);
  }

  // Energy integration
  float dt = (now - lastEnergyMs_) / 3600000.0f;
  lastEnergyMs_ = now;
  if (st_.online) {
    st_.energyWh += st_.vOut * st_.iOut * dt;
    st_.chargeAh += st_.iOut * dt;
  }
}

// Software helper for the slow built-in current limit. Proportional step on
// the current error, using the load's apparent resistance (V/I) to turn amps
// into volts, with half gain and step limits to avoid hunting. The
// rectifier's own limit stays set to the same value as a backstop.
void Flatpack::runAssist() {
  if (!assist_ || !st_.online || !targetsValid_) {
    if (fabsf(cmdV_ - tgtV_) >= 0.01f) { cmdV_ = tgtV_; cmdDirty_ = true; }
    return;
  }
  const float i = st_.iOut, v = st_.vOut;
  const float err = i - tgtI_;                       // + = over the limit
  const float r = (i > 0.2f) ? v / i : 1000.0f;      // apparent load resistance
  float newV = cmdV_;
  if (err > CC_ASSIST_DEADBAND) {
    newV -= constrain(err * r * 0.5f, 0.02f, CC_ASSIST_MAX_DOWN);
  } else if (err < -CC_ASSIST_DEADBAND && cmdV_ < tgtV_) {
    // Climb back towards the user's voltage, faster if the load has gone
    newV += (i < 0.1f) ? CC_ASSIST_MAX_UP * 2 : constrain(-err * r * 0.5f, 0.02f, CC_ASSIST_MAX_UP);
  }
  newV = constrain(newV, V_MIN, tgtV_);
  if (fabsf(newV - cmdV_) >= 0.01f) { cmdV_ = newV; cmdDirty_ = true; }
}

const char* Flatpack::warnName(int field, int bit) {
  static const char* f1[8] = {"OVS lock out", "Module fail (primary)", "Module fail (secondary)",
                              "High mains", "Low mains", "High temperature", "Low temperature",
                              "Current limit"};
  static const char* f2[8] = {"Internal voltage", "Module fail", "Module fail (secondary)",
                              "Fan 1 speed low", "Fan 2 speed low", "Sub-module 1 fail",
                              "Fan 3 speed low", "Inner voltage"};
  if (bit < 0 || bit > 7) return "?";
  return field == 0 ? f1[bit] : f2[bit];
}

const char* Flatpack::stateName(uint8_t s) {
  switch (s) {
    case FP_STATE_NORMAL:  return "NORMAL";
    case FP_STATE_WARNING: return "WARNING";
    case FP_STATE_ALARM:   return "ALARM";
    case FP_STATE_WALKIN:  return "WALK-IN";
    case FP_STATE_OFFLINE: return "OFFLINE";
    default:               return "UNKNOWN";
  }
}
