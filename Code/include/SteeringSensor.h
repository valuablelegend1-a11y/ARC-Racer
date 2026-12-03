/*
 * AS5600 magnetic rotary encoder reader.
 *
 * The AS5600 reports an absolute 0..4095 angle for one mechanical turn.
 * For a steering wheel that can turn more than 360 degrees we count wraps and
 * keep a continuous 32-bit position, then map that position onto the selected
 * lock-to-lock range.
 */
#pragma once

#include <Arduino.h>
#include <Wire.h>
#include "Config.h"
#include "Settings.h"

class SteeringSensor
{
public:
  bool begin(TwoWire &wire, const Settings &settings);
  void update();

  bool present() const;
  bool magnetDetected() const;
  bool magnetOk() const;
  uint8_t magnetStatus() const;

  uint16_t raw() const { return _lastRaw; }
  float angleDeg() const;
  int16_t steeringValue() const;
  uint16_t rangeDeg() const { return _rangeDeg; }
  uint16_t centerRaw() const { return _centerRaw; }
  float deadzoneDeg() const { return _deadzoneDeg; }
  bool invert() const { return _invert; }

  void applySettings(const Settings &settings);
  void setRangeDeg(uint16_t degrees);
  void setInvert(bool inverted) { _invert = inverted; }
  void setDeadzoneDeg(float degrees);
  void setCenterRaw(uint16_t raw);

  // Make the current physical position the centre and return the raw value.
  uint16_t recenter();

private:
  bool readRaw(uint16_t &raw);
  void readStatus();
  static int16_t shortestDelta(uint16_t from, uint16_t to);

  TwoWire *_wire = nullptr;
  bool _present = false;
  bool _magnetDetected = false;
  bool _magnetOk = false;
  uint8_t _magnetStatus = 0;

  uint16_t _lastRaw = 0;
  int32_t _unwrapped = 0;
  float _filtered = 0.0f;

  uint16_t _centerRaw = 0;
  int32_t _centerCounts = 0;
  uint16_t _rangeDeg = DEFAULT_STEERING_RANGE_DEG;
  bool _invert = false;
  float _deadzoneDeg = DEFAULT_CENTER_DEADZONE_DEG;

  uint32_t _lastPollMs = 0;
  uint32_t _lastGoodMs = 0;
  uint32_t _lastStatusMs = 0;
};
