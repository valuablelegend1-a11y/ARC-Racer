/*
 * Small serial configuration console.
 *
 * Commands are intentionally short so they are easy to type in any serial
 * terminal at 115200 baud.
 */
#pragma once

#include <Arduino.h>
#include "Config.h"
#include "Settings.h"

class BleGamepad;
class SteeringSensor;
class ButtonManager;
class F1Telemetry;
class WifiSetup;

class Console
{
public:
  void begin(SettingsStore &store, Settings &settings, SteeringSensor &sensor,
             ButtonManager &buttons, BleGamepad &gamepad,
             F1Telemetry *telemetry = nullptr, WifiSetup *wifi = nullptr);
  void poll();
  void printStatus();
  void printHelp();

private:
  void handleLine(String line);
  void printStream();
  void printWifiStatus();
  void printF1Status();
  void printOk(const char *message);
  void printErr(const char *message);

  SettingsStore *_store = nullptr;
  Settings *_settings = nullptr;
  SteeringSensor *_sensor = nullptr;
  ButtonManager *_buttons = nullptr;
  BleGamepad *_gamepad = nullptr;
  F1Telemetry *_telemetry = nullptr;
  WifiSetup *_wifi = nullptr;

  String _line;
  bool _stream = false;
  uint32_t _lastStreamMs = 0;
};
