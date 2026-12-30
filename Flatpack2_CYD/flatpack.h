#pragma once
#include <Arduino.h>

// Rectifier state, decoded from the low byte of the 0x05XX40YY status frame ID.
enum FpState : uint8_t {
  FP_STATE_OFFLINE = 0x00,
  FP_STATE_NORMAL  = 0x04,
  FP_STATE_WARNING = 0x08,
  FP_STATE_ALARM   = 0x0C,
  FP_STATE_WALKIN  = 0x10,
};

struct FpStatus {
  bool     online = false;       // status frame seen within STATUS_TIMEOUT_MS
  bool     haveSerial = false;
  uint8_t  serial[6] = {0};      // BCD, as printed on the label
  uint8_t  psuId = 0;            // ID the rectifier reports in its status frames
  uint8_t  state = FP_STATE_OFFLINE;
  float    vOut = 0;             // V
  float    iOut = 0;             // A, corrected with IOUT_OFFSET (used everywhere)
  float    iOutRaw = 0;          // A, as reported by the rectifier
  uint16_t vIn = 0;              // V AC (mains)
  int8_t   tIntake = 0;          // degC
  int8_t   tOutlet = 0;          // degC
  uint8_t  warnBits[2] = {0, 0};
  uint8_t  alarmBits[2] = {0, 0};
  uint32_t lastStatusMs = 0;
  uint32_t rxFrames = 0;
  uint32_t txFrames = 0;
  uint32_t txErrors = 0;
  bool     busOff = false;
  uint32_t dropouts = 0;         // times the status stream stopped for > STATUS_TIMEOUT_MS
  double   energyWh = 0;         // integrated output energy since reset
  double   chargeAh = 0;
};

class Flatpack {
public:
  bool begin(int txPin, int rxPin);
  void poll();                                   // call often from loop()
  void setTargets(float volts, float amps, float ovp);
  void saveDefaultVoltage(float volts);          // 0x05XX9C00 (non-volatile in PSU)
  void resetEnergy() { st_.energyWh = 0; st_.chargeAh = 0; }
  const FpStatus& status() const { return st_; }
  String serialString() const;

  // Fast CC assist: when the measured current is over the limit, the
  // controller lowers the voltage setpoint itself (the rectifier follows a
  // voltage change almost instantly, but its own current limit is slow).
  void setAssist(bool on) { assist_ = on; }
  bool assist() const { return assist_; }
  bool assistActive() const { return assist_ && cmdV_ < tgtV_ - 0.05f; }
  float commandV() const { return cmdV_; }

  float targetV() const { return tgtV_; }
  float targetI() const { return tgtI_; }
  float targetOvp() const { return tgtOvp_; }

  static const char* warnName(int field, int bit);
  static const char* stateName(uint8_t s);

private:
  void handleFrame(uint32_t id, const uint8_t* d, uint8_t len);
  bool send(uint32_t id, const uint8_t* d, uint8_t len);
  void sendLogin();
  void sendSetpoints();
  void runAssist();
  void sendAlarmRequest(bool alarms);
  void setSerial(const uint8_t* s);

  FpStatus st_;
  float tgtV_ = 0, tgtI_ = 0, tgtOvp_ = 0;
  bool  targetsValid_ = false;
  bool  targetsDirty_ = false;
  bool  assist_ = false;
  float cmdV_ = 0;             // voltage actually sent (= tgtV_ unless the assist is acting)
  bool  cmdDirty_ = false;
  bool  newStatus_ = false;
  uint32_t lastRefresh_ = 0;
  uint32_t lastAlarmReq_ = 0;
  bool  alarmReqToggle_ = false;
  uint32_t lastEnergyMs_ = 0;
  uint32_t lastBusCheck_ = 0;
};
