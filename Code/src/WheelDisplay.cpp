#include "WheelDisplay.h"

#if ARC_DISPLAY_DRIVER == DISPLAY_PARALLEL
#include <LiquidCrystal.h>
LiquidCrystal lcd(PIN_LCD_RS, PIN_LCD_EN, PIN_LCD_D4, PIN_LCD_D5, PIN_LCD_D6, PIN_LCD_D7);
#elif ARC_DISPLAY_DRIVER == DISPLAY_I2C
#include <Wire.h>
#include <LiquidCrystal_PCF8574.h>
LiquidCrystal_PCF8574 lcd(LCD_I2C_ADDRESS);
#endif

namespace
{
constexpr uint32_t UPDATE_INTERVAL_MS = 200;
constexpr uint32_t SPLASH_TIME_MS = 1500;
} // namespace

void WheelDisplay::begin()
{
#if ARC_DISPLAY_DRIVER == DISPLAY_NONE
  _available = false;
#elif ARC_DISPLAY_DRIVER == DISPLAY_PARALLEL
  lcd.begin(LCD_COLS, LCD_ROWS);
  lcd.clear();
  lcd.noCursor();
  lcd.noBlink();

  writeLine(0, "ARC-RACER WHEEL");
  writeLine(1, "BLE SIM WHEEL");
  _available = true;
  _splashUntilMs = millis() + SPLASH_TIME_MS;
#elif ARC_DISPLAY_DRIVER == DISPLAY_I2C
  lcd.begin(LCD_I2C_COLS, LCD_I2C_ROWS);
  // The library calls Wire.begin() internally; re-apply our pins and clock so
  // the AS5600 keeps running at the requested bus speed.
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, I2C_CLOCK_HZ);
  lcd.setBacklight(255);
  lcd.clear();
  lcd.noCursor();
  lcd.noBlink();

  writeLine(0, "ARC-RACER WHEEL");
  writeLine(1, "BLE SIM WHEEL");
  _available = true;
  _splashUntilMs = millis() + SPLASH_TIME_MS;
#endif
}

void WheelDisplay::update(bool connected, bool encoderHealthy, bool magnetHealthy,
                          float angleDeg, uint16_t rangeDeg, uint8_t buttonMask)
{
  if (!_available)
    return;

  uint32_t now = millis();
  if ((uint32_t)(now - _lastUpdateMs) < UPDATE_INTERVAL_MS)
    return;
  _lastUpdateMs = now;

  if (now < _splashUntilMs)
    return;

  char line0[24];
  char line1[24];

  if (!encoderHealthy)
  {
    snprintf(line0, sizeof(line0), "ENC:I2C ERROR");
    snprintf(line1, sizeof(line1), "CHECK WIRING");
  }
  else if (!magnetHealthy)
  {
    snprintf(line0, sizeof(line0), "ENC:NO MAGNET");
    snprintf(line1, sizeof(line1), "CHECK MAGNET");
  }
  else
  {
    snprintf(line0, sizeof(line0), "BLE:%s %uDEG",
             connected ? "CONN" : "WAIT", (unsigned)rangeDeg);

    char bar[BUTTON_COUNT + 1];
    formatButtonBar(bar, sizeof(bar), buttonMask);
    snprintf(line1, sizeof(line1), "%6.1f [%s]", angleDeg, bar);
  }

  writeLine(0, line0);
  writeLine(1, line1);
}

void WheelDisplay::writeLine(uint8_t row, const char *text)
{
  if (!_available || row >= LCD_ROWS)
    return;

#if ARC_DISPLAY_DRIVER != DISPLAY_NONE
  char padded[LCD_COLS + 1];
  size_t len = strlen(text);
  if (len > LCD_COLS)
    len = LCD_COLS;
  memcpy(padded, text, len);
  for (size_t i = len; i < LCD_COLS; ++i)
    padded[i] = ' ';
  padded[LCD_COLS] = '\0';

  if (strcmp(padded, _lastLines[row]) == 0)
    return;

  strcpy(_lastLines[row], padded);
  lcd.setCursor(0, row);
  lcd.print(padded);
#endif
}

void WheelDisplay::formatButtonBar(char *out, size_t outSize, uint8_t mask) const
{
  if (outSize == 0)
    return;

  size_t count = 0;
  for (uint8_t i = 0; i < BUTTON_COUNT && count + 1 < outSize; ++i)
  {
    out[count++] = (mask & (1u << i)) ? '1' : '0';
  }
  out[count] = '\0';
}
