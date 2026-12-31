#pragma once
// Fast over-voltage trip using the ESP32's ADC on a divider from the
// rectifier's DC+ (before the output switch). A high-priority task samples
// about every 0.2 ms and, while the output is ON, switches it OFF itself
// within about 2 ms of the voltage going over the trip point.
#include <Arduino.h>

namespace Ovp {
  void  begin();                       // starts the sampling task (if enabled)
  void  arm(bool on);                  // on = output is ON and should be protected
  void  setTrip(float volts);          // trip point in volts (see tracking in app.cpp)
  float trip();
  float volts();                       // latest filtered ADC voltage
  bool  tripped();                     // latched until clearTrip()
  float trippedAt();                   // voltage that caused the trip
  void  clearTrip();
  bool  calibrated();
  bool  calibrate(float referenceVolts);  // scale the ADC to match a known voltage
  void  setScale(float voltsPerMillivolt);
  float scale();
}
