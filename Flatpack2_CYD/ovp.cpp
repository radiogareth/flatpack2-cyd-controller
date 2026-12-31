#include "ovp.h"
#include "config.h"

#if OV_TRIP_ENABLE

static volatile bool  s_armed = false;
static volatile bool  s_tripped = false;
static volatile float s_tripV = 99.0f;
static volatile float s_trippedAt = 0;
static volatile float s_volts = 0;
static volatile uint32_t s_tripMv = 0xFFFFFFFF;   // trip point in ADC millivolts (fast compare)
static float s_scale = (OV_DIVIDER_TOP + OV_DIVIDER_BOTTOM) / (float)OV_DIVIDER_BOTTOM / 1000.0f;
static bool  s_calibrated = false;

static inline void outputOffNow() {
#if OUTPUT_SWITCH_PIN >= 0
  digitalWrite(OUTPUT_SWITCH_PIN, OUTPUT_SWITCH_ACTIVE_LOW ? HIGH : LOW);
#endif
}

static void updateTripMv() {
  s_tripMv = (uint32_t)(s_tripV / s_scale);
}

static void ovpTask(void*) {
  uint8_t over = 0;
  float filt = 0;
  for (;;) {
    // A burst of 5 samples ~0.2 ms apart, then yield for one 1 ms tick.
    for (int k = 0; k < 5; k++) {
      uint32_t mv = analogReadMilliVolts(OV_SENSE_PIN);
      if (s_armed && mv > s_tripMv) {
        if (++over >= OV_CONFIRM_SAMPLES) {
          outputOffNow();                 // act first, report after
          s_armed = false;
          s_tripped = true;
          s_trippedAt = mv * s_scale;
          over = 0;
        }
      } else {
        over = 0;
      }
      filt += (mv * s_scale - filt) * 0.05f;   // smoothed value for display
      delayMicroseconds(200);
    }
    s_volts = filt;
    vTaskDelay(1);
  }
}

namespace Ovp {
  void begin() {
    pinMode(OV_SENSE_PIN, INPUT);
    // Prime the filter so the first readings aren't zero
    uint32_t mv = analogReadMilliVolts(OV_SENSE_PIN);
    s_volts = mv * s_scale;
    updateTripMv();
    xTaskCreatePinnedToCore(ovpTask, "ovp", 3072, nullptr, 5, nullptr, 0);
  }
  void  arm(bool on) { s_armed = on; }
  void  setTrip(float v) { s_tripV = v; updateTripMv(); }
  float trip() { return s_tripV; }
  float volts() { return s_volts; }
  bool  tripped() { return s_tripped; }
  float trippedAt() { return s_trippedAt; }
  void  clearTrip() { s_tripped = false; }
  bool  calibrated() { return s_calibrated; }
  void  setScale(float k) { if (k > 0.001f && k < 0.1f) { s_scale = k; s_calibrated = true; updateTripMv(); } }
  float scale() { return s_scale; }
  bool  calibrate(float ref) {
    // Average 64 readings
    uint32_t sum = 0;
    for (int i = 0; i < 64; i++) { sum += analogReadMilliVolts(OV_SENSE_PIN); delay(1); }
    float mv = sum / 64.0f;
    if (mv < 500.0f || ref < 40.0f) return false;   // divider missing or no voltage
    float k = ref / mv;
    float nominal = (OV_DIVIDER_TOP + OV_DIVIDER_BOTTOM) / (float)OV_DIVIDER_BOTTOM / 1000.0f;
    if (k < nominal * 0.85f || k > nominal * 1.15f) return false;  // more than 15 % off: wiring fault
    setScale(k);
    return true;
  }
}

#else   // OV trip disabled: harmless stubs

namespace Ovp {
  void  begin() {}
  void  arm(bool) {}
  void  setTrip(float) {}
  float trip() { return 0; }
  float volts() { return 0; }
  bool  tripped() { return false; }
  float trippedAt() { return 0; }
  void  clearTrip() {}
  bool  calibrated() { return false; }
  bool  calibrate(float) { return false; }
  void  setScale(float) {}
  float scale() { return 0; }
}

#endif
