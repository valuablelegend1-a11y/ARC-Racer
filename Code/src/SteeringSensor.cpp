#include "SteeringSensor.h"

#include <math.h>

namespace
{
constexpr float COUNTS_PER_REV = 4096.0f;
constexpr float DEGREES_PER_REV = 360.0f;
constexpr uint32_t PRESENT_TIMEOUT_MS = 1000;
constexpr uint32_t STATUS_POLL_MS = 500;
} // namespace

bool SteeringSensor::begin(TwoWire &wire, const Settings &settings)
{
  _wire = &wire;
  _rangeDeg = settings.rangeDeg;
  _invert = settings.invert;
  _deadzoneDeg = settings.deadzoneDeg;

  uint16_t rawValue = 0;
  if (!readRaw(rawValue))
  {
    _present = false;
    return false;
  }

  _lastRaw = rawValue;
  _unwrapped = 0;
  _filtered = 0.0f;
  _lastGoodMs = millis();
  _present = true;

  _centerRaw = settings.centerValid ? settings.centerRaw : rawValue;
  _centerCounts = settings.centerValid ? shortestDelta(rawValue, _centerRaw) : 0;

  readStatus();
  _lastStatusMs = millis();

  return true;
}

void SteeringSensor::update()
{
  if (_wire == nullptr)
    return;

  uint32_t now = millis();
  if ((uint32_t)(now - _lastPollMs) < ENCODER_POLL_MS)
    return;
  _lastPollMs = now;

  uint16_t rawValue = 0;
  if (!readRaw(rawValue))
  {
    if (_present && (uint32_t)(now - _lastGoodMs) > PRESENT_TIMEOUT_MS)
      _present = false;
    return;
  }

  _present = true;
  _lastGoodMs = now;

  int16_t delta = (int16_t)rawValue - (int16_t)_lastRaw;
  if (delta > 2048)
    delta -= 4096;
  else if (delta < -2048)
    delta += 4096;

  _lastRaw = rawValue;
  _unwrapped += delta;

  // Smooth the continuous position rather than the wrapped raw angle, so
  // filtering still works correctly across the 0/4095 boundary.
  float target = (float)_unwrapped;
  _filtered += ENCODER_FILTER_ALPHA * (target - _filtered);

  if ((uint32_t)(now - _lastStatusMs) >= STATUS_POLL_MS)
  {
    _lastStatusMs = now;
    readStatus();
  }
}

bool SteeringSensor::readRaw(uint16_t &rawValue)
{
  if (_wire == nullptr)
    return false;

  _wire->beginTransmission(AS5600_ADDRESS);
  _wire->write(AS5600_REG_RAW_ANGLE);
  if (_wire->endTransmission(false) != 0)
    return false;

  if (_wire->requestFrom((uint8_t)AS5600_ADDRESS, (uint8_t)2) != 2)
    return false;

  uint8_t high = _wire->read();
  uint8_t low = _wire->read();
  rawValue = (uint16_t)(((uint16_t)high << 8) | low) & 0x0FFF;
  return true;
}

void SteeringSensor::readStatus()
{
  if (_wire == nullptr)
    return;

  _wire->beginTransmission(AS5600_ADDRESS);
  _wire->write(AS5600_REG_STATUS);
  if (_wire->endTransmission(false) != 0)
    return;

  if (_wire->requestFrom((uint8_t)AS5600_ADDRESS, (uint8_t)1) != 1)
    return;

  _magnetStatus = _wire->read();
  _magnetDetected = (_magnetStatus & 0x20) != 0; // MD
  bool tooWeak = (_magnetStatus & 0x10) != 0;    // ML
  bool tooStrong = (_magnetStatus & 0x08) != 0;  // MH
  _magnetOk = _magnetDetected && !tooWeak && !tooStrong;
}

bool SteeringSensor::present() const
{
  return _present && (uint32_t)(millis() - _lastGoodMs) <= PRESENT_TIMEOUT_MS;
}

bool SteeringSensor::magnetDetected() const
{
  return _magnetDetected;
}

bool SteeringSensor::magnetOk() const
{
  return _magnetOk;
}

uint8_t SteeringSensor::magnetStatus() const
{
  return _magnetStatus;
}

float SteeringSensor::angleDeg() const
{
  const float countsPerDegree =
      (COUNTS_PER_REV / DEGREES_PER_REV) * ENCODER_TURNS_PER_WHEEL_TURN;
  float angle = (_filtered - (float)_centerCounts) / countsPerDegree;

  if (_invert)
    angle = -angle;

  if (fabsf(angle) < _deadzoneDeg)
    angle = 0.0f;

  return angle;
}

int16_t SteeringSensor::steeringValue() const
{
  const float halfRange = (float)_rangeDeg * 0.5f;
  if (halfRange <= 0.0f)
    return 16383;

  float normalized = angleDeg() / halfRange;
  if (normalized > 1.0f)
    normalized = 1.0f;
  else if (normalized < -1.0f)
    normalized = -1.0f;

  long value = 16383L + lroundf(normalized * 16384.0f);
  if (value < 0)
    value = 0;
  if (value > 32767)
    value = 32767;
  return (int16_t)value;
}

void SteeringSensor::applySettings(const Settings &settings)
{
  _rangeDeg = settings.rangeDeg;
  _invert = settings.invert;
  _deadzoneDeg = settings.deadzoneDeg;

  if (settings.centerValid && settings.centerRaw != _centerRaw)
  {
    setCenterRaw(settings.centerRaw);
  }
}

void SteeringSensor::setRangeDeg(uint16_t degrees)
{
  if (degrees < MIN_STEERING_RANGE_DEG)
    degrees = MIN_STEERING_RANGE_DEG;
  if (degrees > MAX_STEERING_RANGE_DEG)
    degrees = MAX_STEERING_RANGE_DEG;
  _rangeDeg = degrees;
}

void SteeringSensor::setDeadzoneDeg(float degrees)
{
  if (degrees < 0.0f)
    degrees = 0.0f;
  if (degrees > 45.0f)
    degrees = 45.0f;
  _deadzoneDeg = degrees;
}

void SteeringSensor::setCenterRaw(uint16_t raw)
{
  if (raw > 4095)
    raw = 4095;
  _centerRaw = raw;
  _centerCounts = _unwrapped + shortestDelta(_lastRaw, _centerRaw);
  _filtered = (float)_unwrapped; // avoid a visible jump caused by filter lag
}

uint16_t SteeringSensor::recenter()
{
  _centerRaw = _lastRaw;
  _centerCounts = _unwrapped;
  _filtered = (float)_unwrapped;
  return _centerRaw;
}

int16_t SteeringSensor::shortestDelta(uint16_t from, uint16_t to)
{
  int16_t delta = (int16_t)to - (int16_t)from;
  if (delta > 2048)
    delta -= 4096;
  else if (delta < -2048)
    delta += 4096;
  return delta;
}
