/*
 * Debounced limit-switch inputs and their mapping to HID button numbers.
 */
#pragma once

#include <Arduino.h>
#include "Config.h"
#include "Settings.h"

class BleGamepad;

class DebouncedInput
{
public:
  void begin(uint8_t pin, bool activeLow, uint16_t debounceMs);
  bool update();
  bool pressed() const { return _stable; }

private:
  uint8_t _pin = 0;
  bool _activeLow = true;
  uint16_t _debounceMs = BUTTON_DEBOUNCE_MS;
  bool _stable = false;
  bool _lastRead = false;
  uint32_t _lastChangeMs = 0;
};

class ButtonManager
{
public:
  void begin(const Settings &settings, BleGamepad *gamepad);
  void update();
  void setConnected(bool connected);
  void applySettings(const Settings &settings);

  bool setMapping(uint8_t physicalIndex, uint8_t hidButton);
  uint8_t hidFor(uint8_t physicalIndex) const;
  bool pressed(uint8_t physicalIndex) const;
  uint8_t pressedMask() const;

  static const char *name(uint8_t physicalIndex);

private:
  void pressHid(uint8_t hidButton);
  void releaseHid(uint8_t hidButton);
  void releaseAllHid();
  void resync();

  DebouncedInput _inputs[BUTTON_COUNT];
  uint8_t _map[BUTTON_COUNT] = {0};
  // Reference count per HID button so several physical switches can safely
  // share one HID button without releasing it early.
  uint8_t _hidRefCount[GAMEPAD_MAX_BUTTONS + 1] = {0};
  BleGamepad *_gamepad = nullptr;
  bool _connected = false;
};
