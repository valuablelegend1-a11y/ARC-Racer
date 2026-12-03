#include "Settings.h"

namespace
{
const char *NVS_NAMESPACE = "arcracer";

uint16_t clampRange(uint16_t value)
{
  if (value < MIN_STEERING_RANGE_DEG)
    return MIN_STEERING_RANGE_DEG;
  if (value > MAX_STEERING_RANGE_DEG)
    return MAX_STEERING_RANGE_DEG;
  return value;
}
} // namespace

Settings SettingsStore::defaults() const
{
  Settings s{};
  s.centerRaw = 0;
  s.rangeDeg = DEFAULT_STEERING_RANGE_DEG;
  s.invert = DEFAULT_STEERING_INVERT != 0;
  s.deadzoneDeg = DEFAULT_CENTER_DEADZONE_DEG;
  s.centerValid = false;

  for (uint8_t i = 0; i < BUTTON_COUNT; ++i)
  {
    uint8_t hid = BUTTONS[i].defaultHidButton;
    if (hid < 1)
      hid = 1;
    if (hid > GAMEPAD_MAX_BUTTONS)
      hid = GAMEPAD_MAX_BUTTONS;
    s.buttonMap[i] = hid;
  }
  return s;
}

bool SettingsStore::begin()
{
  if (!_begun)
  {
    _begun = _prefs.begin(NVS_NAMESPACE, false);
  }
  return _begun;
}

bool SettingsStore::load(Settings &out)
{
  out = defaults();
  if (!begin())
    return false;

  if (!_prefs.isKey("version"))
    return false;

  out.centerRaw = _prefs.getUShort("center", out.centerRaw);
  out.rangeDeg = clampRange(_prefs.getUShort("range", out.rangeDeg));
  out.invert = _prefs.getBool("invert", out.invert);
  out.deadzoneDeg = _prefs.getFloat("deadzone", out.deadzoneDeg);

  uint8_t storedMap[BUTTON_COUNT] = {0};
  size_t storedLen = _prefs.getBytes("map", storedMap, sizeof(storedMap));
  if (storedLen == sizeof(storedMap))
  {
    for (uint8_t i = 0; i < BUTTON_COUNT; ++i)
    {
      if (storedMap[i] >= 1 && storedMap[i] <= GAMEPAD_MAX_BUTTONS)
        out.buttonMap[i] = storedMap[i];
    }
  }

  out.centerValid = _prefs.getBool("centerValid", false) && out.centerRaw < 4096;

  // Sanity limits protect against a corrupted NVS value.
  if (out.centerRaw > 4095)
    out.centerRaw = 0;
  if (out.deadzoneDeg < 0.0f)
    out.deadzoneDeg = 0.0f;
  if (out.deadzoneDeg > 45.0f)
    out.deadzoneDeg = 45.0f;

  return true;
}

bool SettingsStore::save(const Settings &settings)
{
  if (!begin())
    return false;

  Settings s = settings;
  s.rangeDeg = clampRange(s.rangeDeg);

  bool ok = true;
  ok &= _prefs.putUShort("version", 1) > 0;
  ok &= _prefs.putUShort("center", s.centerRaw) > 0;
  ok &= _prefs.putUShort("range", s.rangeDeg) > 0;
  ok &= _prefs.putBool("invert", s.invert) > 0;
  ok &= _prefs.putFloat("deadzone", s.deadzoneDeg) > 0;
  ok &= _prefs.putBytes("map", s.buttonMap, sizeof(s.buttonMap)) == sizeof(s.buttonMap);
  ok &= _prefs.putBool("centerValid", s.centerValid) > 0;
  return ok;
}

bool SettingsStore::reset(Settings &out)
{
  if (begin())
  {
    _prefs.clear();
  }
  out = defaults();
  return save(out);
}
