#include "ButtonManager.h"

#include <BleGamepad.h>

void DebouncedInput::begin(uint8_t pin, bool activeLow, uint16_t debounceMs)
{
  _pin = pin;
  _activeLow = activeLow;
  _debounceMs = debounceMs;

  pinMode(_pin, _activeLow ? INPUT_PULLUP : INPUT_PULLDOWN);

  // Let the pull-up settle before taking the initial sample.
  delay(2);

  bool raw = digitalRead(_pin) == HIGH;
  bool pressedNow = _activeLow ? !raw : raw;
  _lastRead = pressedNow;
  _stable = pressedNow;
  _lastChangeMs = millis();
}

bool DebouncedInput::update()
{
  bool raw = digitalRead(_pin) == HIGH;
  bool pressedNow = _activeLow ? !raw : raw;

  if (pressedNow != _lastRead)
  {
    _lastRead = pressedNow;
    _lastChangeMs = millis();
  }

  if ((uint32_t)(millis() - _lastChangeMs) >= _debounceMs && pressedNow != _stable)
  {
    _stable = pressedNow;
    return true;
  }

  return false;
}

void ButtonManager::begin(const Settings &settings, BleGamepad *gamepad)
{
  _gamepad = gamepad;
  _connected = false;

  for (uint8_t i = 0; i < BUTTON_COUNT; ++i)
  {
    _inputs[i].begin(BUTTONS[i].pin, BUTTON_ACTIVE_LOW != 0, BUTTON_DEBOUNCE_MS);
    _map[i] = settings.buttonMap[i];
  }

  for (uint8_t i = 0; i <= GAMEPAD_MAX_BUTTONS; ++i)
    _hidRefCount[i] = 0;
}

void ButtonManager::update()
{
  for (uint8_t i = 0; i < BUTTON_COUNT; ++i)
  {
    if (!_inputs[i].update())
      continue;

    if (_inputs[i].pressed())
      pressHid(_map[i]);
    else
      releaseHid(_map[i]);
  }
}

void ButtonManager::setConnected(bool connected)
{
  if (connected == _connected)
    return;

  if (!connected)
  {
    releaseAllHid();
    _connected = false;
    return;
  }

  _connected = true;
  releaseAllHid();
  resync();
}

void ButtonManager::applySettings(const Settings &settings)
{
  releaseAllHid();
  for (uint8_t i = 0; i < BUTTON_COUNT; ++i)
    _map[i] = settings.buttonMap[i];

  if (_connected)
    resync();
}

bool ButtonManager::setMapping(uint8_t physicalIndex, uint8_t hidButton)
{
  if (physicalIndex >= BUTTON_COUNT || hidButton < 1 || hidButton > GAMEPAD_MAX_BUTTONS)
    return false;

  uint8_t oldButton = _map[physicalIndex];
  if (oldButton == hidButton)
    return true;

  if (_connected && _inputs[physicalIndex].pressed())
    releaseHid(oldButton);

  _map[physicalIndex] = hidButton;

  if (_connected && _inputs[physicalIndex].pressed())
    pressHid(hidButton);

  return true;
}

uint8_t ButtonManager::hidFor(uint8_t physicalIndex) const
{
  if (physicalIndex >= BUTTON_COUNT)
    return 0;
  return _map[physicalIndex];
}

bool ButtonManager::pressed(uint8_t physicalIndex) const
{
  if (physicalIndex >= BUTTON_COUNT)
    return false;
  return _inputs[physicalIndex].pressed();
}

uint8_t ButtonManager::pressedMask() const
{
  uint8_t mask = 0;
  for (uint8_t i = 0; i < BUTTON_COUNT; ++i)
  {
    if (_inputs[i].pressed())
      mask |= (uint8_t)(1u << i);
  }
  return mask;
}

const char *ButtonManager::name(uint8_t physicalIndex)
{
  if (physicalIndex >= BUTTON_COUNT)
    return "?";
  return BUTTONS[physicalIndex].name;
}

void ButtonManager::pressHid(uint8_t hidButton)
{
  if (!_connected || _gamepad == nullptr)
    return;
  if (hidButton < 1 || hidButton > GAMEPAD_MAX_BUTTONS)
    return;

  if (_hidRefCount[hidButton] == 0)
    _gamepad->press(hidButton);

  if (_hidRefCount[hidButton] < 255)
    ++_hidRefCount[hidButton];
}

void ButtonManager::releaseHid(uint8_t hidButton)
{
  if (hidButton < 1 || hidButton > GAMEPAD_MAX_BUTTONS)
    return;
  if (_hidRefCount[hidButton] == 0)
    return;

  --_hidRefCount[hidButton];

  if (_hidRefCount[hidButton] == 0 && _gamepad != nullptr)
    _gamepad->release(hidButton);
}

void ButtonManager::releaseAllHid()
{
  for (uint8_t i = 1; i <= GAMEPAD_MAX_BUTTONS; ++i)
  {
    if (_hidRefCount[i] == 0)
      continue;

    if (_gamepad != nullptr)
      _gamepad->release(i);
    _hidRefCount[i] = 0;
  }
}

void ButtonManager::resync()
{
  for (uint8_t i = 0; i < BUTTON_COUNT; ++i)
  {
    if (_inputs[i].pressed())
      pressHid(_map[i]);
  }
}
