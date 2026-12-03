/*
 * Optional 16x2 character LCD.
 *
 * Default driver is a bare 16-pin HD44780 module wired in 4-bit parallel mode.
 * Set ARC_DISPLAY_DRIVER to DISPLAY_I2C for a PCF8574 backpack, or
 * DISPLAY_NONE to build without a display.
 */
#pragma once

#include <Arduino.h>
#include "Config.h"
#include "TelemetryData.h"

class WheelDisplay
{
public:
  void begin();
  void update(bool connected, bool encoderHealthy, bool magnetHealthy,
              float angleDeg, uint16_t rangeDeg, uint8_t buttonMask,
              const F1TelemetryState &telemetry, const WifiStatus &wifi);

  bool available() const { return _available; }

private:
  void writeLine(uint8_t row, const char *text);
  void formatButtonBar(char *out, size_t outSize, uint8_t mask) const;

  bool _available = false;
  uint32_t _splashUntilMs = 0;
  uint32_t _lastUpdateMs = 0;
  char _lastLines[LCD_ROWS][LCD_COLS + 1] = {{0}};
};
