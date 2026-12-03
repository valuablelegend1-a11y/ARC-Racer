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
constexpr uint32_t UPDATE_INTERVAL_MS = 100;
constexpr uint32_t SPLASH_TIME_MS = 1500;

#if ARC_F1_TELEMETRY
void formatLapTime(char *out, size_t outSize, uint32_t ms)
{
  const uint32_t totalSeconds = ms / 1000;
  const uint32_t minutes = totalSeconds / 60;
  const uint32_t seconds = totalSeconds % 60;
  const uint32_t millisPart = ms % 1000;

  snprintf(out, outSize, "%u:%02u.%03u",
           (unsigned)minutes, (unsigned)seconds, (unsigned)millisPart);
}
#endif

#if ARC_DISPLAY_DRIVER != DISPLAY_NONE
void splashLines(char *line0, size_t line0Size, char *line1, size_t line1Size)
{
#if ARC_F1_TELEMETRY
  snprintf(line0, line0Size, "ARC-RACER F1");
  snprintf(line1, line1Size, "WHEEL + WIFI");
#else
  snprintf(line0, line0Size, "ARC-RACER WHEEL");
  snprintf(line1, line1Size, "BLE SIM WHEEL");
#endif
}
#endif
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

  char line0[24];
  char line1[24];
  splashLines(line0, sizeof(line0), line1, sizeof(line1));
  writeLine(0, line0);
  writeLine(1, line1);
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

  char line0[24];
  char line1[24];
  splashLines(line0, sizeof(line0), line1, sizeof(line1));
  writeLine(0, line0);
  writeLine(1, line1);
  _available = true;
  _splashUntilMs = millis() + SPLASH_TIME_MS;
#endif
}

void WheelDisplay::update(bool connected, bool encoderHealthy, bool magnetHealthy,
                          float angleDeg, uint16_t rangeDeg, uint8_t buttonMask,
                          const F1TelemetryState &telemetry, const WifiStatus &wifi)
{
#if !ARC_F1_TELEMETRY
  (void)telemetry;
  (void)wifi;
#endif

  if (!_available)
    return;

  const uint32_t now = millis();
  if ((uint32_t)(now - _lastUpdateMs) < UPDATE_INTERVAL_MS)
    return;
  _lastUpdateMs = now;

  if (now < _splashUntilMs)
    return;

  // Generously sized; writeLine() pads/truncates to the 16-column LCD.
  char line0[40];
  char line1[40];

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
#if ARC_F1_TELEMETRY
    if (telemetry.active)
    {
      // 16x2 lap dashboard.  Example:
      //   L3 1:23.456 P1
      //   G4 287KMH 12150
      char lapTime[16];
      formatLapTime(lapTime, sizeof(lapTime), telemetry.currentLapTimeMs);

      char lapText[5];
      if (telemetry.currentLap > 0)
        snprintf(lapText, sizeof(lapText), "L%u", (unsigned)telemetry.currentLap);
      else
        snprintf(lapText, sizeof(lapText), "L-");

      if (telemetry.position > 0)
        snprintf(line0, sizeof(line0), "%s %s P%u",
                 lapText, lapTime, (unsigned)telemetry.position);
      else
        snprintf(line0, sizeof(line0), "%s %s P-",
                 lapText, lapTime);

      char gearText[8];
      if (telemetry.gear < 0)
        snprintf(gearText, sizeof(gearText), "R");
      else if (telemetry.gear == 0)
        snprintf(gearText, sizeof(gearText), "N");
      else
        snprintf(gearText, sizeof(gearText), "%d", (int)telemetry.gear);

      const unsigned speed = telemetry.speedKph > 999 ? 999 : telemetry.speedKph;
      snprintf(line1, sizeof(line1), "G%s %3uKMH %5u", gearText, speed,
               (unsigned)telemetry.rpm);
    }
    else if (wifi.connected)
    {
      // Wi-Fi is up but the game is not sending telemetry yet.  Showing the IP
      // here makes the game's UDP destination easy to find.
      snprintf(line0, sizeof(line0), "F1 WAIT UDP");
      snprintf(line1, sizeof(line1), "%s", wifi.ip[0] != '\0' ? wifi.ip : "NO IP");
    }
    else if (wifi.connecting)
    {
      snprintf(line0, sizeof(line0), "WIFI CONNECT");
      snprintf(line1, sizeof(line1), "%s",
               wifi.ssid[0] != '\0' ? wifi.ssid : "PLEASE WAIT");
    }
    else if (wifi.portalActive || !wifi.hasCredentials)
    {
      snprintf(line0, sizeof(line0), "WIFI SETUP");
      snprintf(line1, sizeof(line1), "%s",
               wifi.apIp[0] != '\0' ? wifi.apIp : "192.168.4.1");
    }
    else
    {
      snprintf(line0, sizeof(line0), "WIFI NO LINK");
      snprintf(line1, sizeof(line1), "SETUP: BOOT+PAD");
    }
#else
    snprintf(line0, sizeof(line0), "BLE:%s %uDEG",
             connected ? "CONN" : "WAIT", (unsigned)rangeDeg);

    char bar[BUTTON_COUNT + 1];
    formatButtonBar(bar, sizeof(bar), buttonMask);
    snprintf(line1, sizeof(line1), "%6.1f [%s]", angleDeg, bar);
#endif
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
