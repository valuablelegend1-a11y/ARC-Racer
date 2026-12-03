/*
 * Runtime settings, persisted in ESP32 non-volatile storage (NVS).
 */
#pragma once

#include <Arduino.h>
#include <Preferences.h>
#include "Config.h"

struct Settings
{
  uint16_t centerRaw;      // AS5600 raw value at mechanical centre (0..4095)
  uint16_t rangeDeg;       // total lock-to-lock steering range
  bool invert;             // flip steering direction
  float deadzoneDeg;       // small dead zone around centre
  uint8_t buttonMap[BUTTON_COUNT]; // physical button -> HID button (1..N)
  bool centerValid;        // false until the first successful calibration
};

class SettingsStore
{
public:
  Settings defaults() const;
  bool load(Settings &out);
  bool save(const Settings &settings);
  bool reset(Settings &out);

private:
  Preferences _prefs;
  bool _begun = false;

  bool begin();
};
