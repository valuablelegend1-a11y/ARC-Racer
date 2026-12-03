#include <Arduino.h>
#include <Wire.h>
#include <BleGamepad.h>

#include "ButtonManager.h"
#include "Config.h"
#include "Console.h"
#include "Settings.h"
#include "SteeringSensor.h"
#include "WheelDisplay.h"

#if ARC_F1_TELEMETRY
#include "F1Telemetry.h"
#include "WifiSetup.h"
#endif

BleGamepad bleGamepad(GAMEPAD_NAME, GAMEPAD_MANUFACTURER, 100);

SettingsStore settingsStore;
Settings settings;
SteeringSensor steering;
ButtonManager buttons;
WheelDisplay display;
Console console;

#if ARC_F1_TELEMETRY
F1Telemetry telemetry;
WifiSetup wifi;
#else
static const F1TelemetryState emptyTelemetry;
static const WifiStatus emptyWifi;
#endif

bool lastConnected = false;
uint32_t lastReportMs = 0;

static void configureGamepad()
{
  BleGamepadConfiguration config;

#if ARC_GAMEPAD_XINPUT
  // Xbox-compatible mode (best for games that only understand XInput).
  config.setGamepadMode(GamepadMode::XInputSeriesX);
#else
  // Generic HID gamepad with a real steering (wheel) axis and 16 buttons.
  config.setGamepadMode(GamepadMode::Generic);
#endif

  config.setAutoReport(false);

#if !ARC_GAMEPAD_XINPUT
  config.setControllerType(CONTROLLER_TYPE_GAMEPAD);
  config.setButtonCount(GAMEPAD_MAX_BUTTONS);
  config.setHatSwitchCount(0);
  config.setWhichAxes(true, false, false, false, false, false, false, false);
  config.setWhichSimulationControls(false, false, false, false, true);
  config.setWhichSpecialButtons(false, false, false, false, false, false, false, false);
  config.setAxesMin(0);
  config.setAxesMax(32767);
  config.setSimulationMin(0);
  config.setSimulationMax(32767);
#endif

  config.setTXPowerLevel(9);
  bleGamepad.begin(&config);
}

static void sendGamepadState()
{
  int16_t value = steering.steeringValue();

#if ARC_GAMEPAD_XINPUT
  bleGamepad.setLeftThumb(value, 0);
#else
  // Expose the same position as a normal X axis *and* as the HID steering
  // control.  Games that expect a wheel axis and games that expect a gamepad
  // axis can both find it.
  bleGamepad.setX(value);
  bleGamepad.setSteering(value);
#endif

  bleGamepad.sendReport();
}

static void updateStatusLed(bool connected, const F1TelemetryState &f1)
{
  const bool fault = !steering.present() || !steering.magnetOk();
  const uint32_t now = millis();
  bool on;

  if (fault)
  {
    // Fast blink: encoder missing or magnet out of range.
    on = ((now / 100) & 1) != 0;
  }
  else if (!connected)
  {
    // Slow blink: advertising, waiting for a host.
    on = ((now / 500) & 1) != 0;
  }
  else
  {
    on = true;
  }

#if ARC_F1_TELEMETRY
  // Shift blinker: invert the normal LED pattern for a short pulse on every
  // gear change.  This is visible whether the LED is solid (BLE connected) or
  // slowly blinking (advertising).
  if (!fault)
  {
    static bool haveGear = false;
    static int8_t lastGear = 0;
    static uint32_t blinkStartMs = 0;

    if (f1.active)
    {
      if (!haveGear)
      {
        haveGear = true;
        lastGear = f1.gear;
        blinkStartMs = now - F1_SHIFT_BLINK_MS;
      }
      else if (f1.gear != lastGear)
      {
        lastGear = f1.gear;
        blinkStartMs = now;
      }
    }
    else
    {
      haveGear = false;
    }

    if (haveGear && (uint32_t)(now - blinkStartMs) < F1_SHIFT_BLINK_MS)
      on = !on;
  }
#else
  (void)f1;
#endif

  const bool level = LED_ACTIVE_HIGH ? on : !on;
  digitalWrite(PIN_STATUS_LED, level ? HIGH : LOW);
}

static void autoCentreIfNeeded()
{
  if (settings.centerValid || !steering.present())
    return;

  settings.centerRaw = steering.raw();
  settings.centerValid = true;
  steering.applySettings(settings);
  settingsStore.save(settings);

  Serial.printf("Auto-centred: raw=%u\n", (unsigned)settings.centerRaw);
}

void setup()
{
  Serial.begin(SERIAL_BAUD);
  delay(100);

  pinMode(PIN_STATUS_LED, OUTPUT);
  digitalWrite(PIN_STATUS_LED, LED_ACTIVE_HIGH ? LOW : HIGH);

  settingsStore.load(settings);

  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, I2C_CLOCK_HZ);

  const bool encoderFound = steering.begin(Wire, settings);
  autoCentreIfNeeded();

  buttons.begin(settings, &bleGamepad);
  display.begin();

  configureGamepad();

#if ARC_F1_TELEMETRY
  const bool forceWifiSetup = buttons.pressed(4) && buttons.pressed(5);
  console.begin(settingsStore, settings, steering, buttons, bleGamepad, &telemetry, &wifi);
  wifi.begin(forceWifiSetup);
  telemetry.begin();
#else
  console.begin(settingsStore, settings, steering, buttons, bleGamepad);
#endif

  Serial.printf("AS5600 encoder: %s\n", encoderFound ? "found" : "NOT FOUND");
  if (encoderFound)
  {
    Serial.printf("Magnet: %s (status=0x%02X)\n",
                  steering.magnetOk() ? "OK" : "CHECK",
                  (unsigned)steering.magnetStatus());
  }
  Serial.printf("Steering range: %u deg, invert=%d\n",
                (unsigned)settings.rangeDeg, settings.invert ? 1 : 0);

#if ARC_DISPLAY_DRIVER == DISPLAY_NONE
  Serial.println("LCD: disabled");
#elif ARC_DISPLAY_DRIVER == DISPLAY_I2C
  Serial.printf("LCD: I2C backpack at 0x%02X\n", LCD_I2C_ADDRESS);
#else
  Serial.println("LCD: 16-pin parallel, 4-bit mode");
#endif

  Serial.println("Pair with 'ARC-Racer Wheel' from your PC's Bluetooth settings.");
}

void loop()
{
  steering.update();
  buttons.update();

#if ARC_F1_TELEMETRY
  wifi.update();
  telemetry.update();
#endif

  const bool connected = bleGamepad.isConnected();

  if (connected != lastConnected)
  {
    if (connected)
    {
      bleGamepad.resetButtons();
      buttons.setConnected(true);
      sendGamepadState();
      Serial.println("BLE host connected");
    }
    else
    {
      buttons.setConnected(false);
      bleGamepad.resetButtons();
      Serial.println("BLE host disconnected");
    }
    lastConnected = connected;
  }

  autoCentreIfNeeded();

  const uint32_t now = millis();
  if (connected && (uint32_t)(now - lastReportMs) >= REPORT_INTERVAL_MS)
  {
    lastReportMs = now;
    sendGamepadState();
  }

  console.poll();

#if ARC_F1_TELEMETRY
  const F1TelemetryState &f1 = telemetry.state();
  const WifiStatus &wifiStatus = wifi.status();
#else
  const F1TelemetryState &f1 = emptyTelemetry;
  const WifiStatus &wifiStatus = emptyWifi;
#endif

  display.update(connected, steering.present(), steering.magnetOk(),
                 steering.angleDeg(), settings.rangeDeg, buttons.pressedMask(),
                 f1, wifiStatus);

  updateStatusLed(connected, f1);

  delay(1);
}
