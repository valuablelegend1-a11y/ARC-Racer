#include "Console.h"

#include <BleGamepad.h>
#include <math.h>
#include "ButtonManager.h"
#include "SteeringSensor.h"

#if ARC_F1_TELEMETRY
#include "F1Telemetry.h"
#include "WifiSetup.h"
#endif

namespace
{
constexpr size_t MAX_LINE_LENGTH = 96;

bool parseLong(const String &text, long &value)
{
  if (text.length() == 0)
    return false;
  char *end = nullptr;
  value = strtol(text.c_str(), &end, 10);
  return end != text.c_str() && *end == '\0';
}

bool parseFloat(const String &text, float &value)
{
  if (text.length() == 0)
    return false;
  char *end = nullptr;
  value = strtof(text.c_str(), &end);
  return end != text.c_str() && *end == '\0';
}

void makeButtonMaskText(char *out, size_t outSize, uint8_t mask)
{
  if (outSize == 0)
    return;
  size_t count = 0;
  for (uint8_t i = 0; i < BUTTON_COUNT && count + 1 < outSize; ++i)
    out[count++] = (mask & (1u << i)) ? '1' : '0';
  out[count] = '\0';
}
} // namespace

void Console::begin(SettingsStore &store, Settings &settings, SteeringSensor &sensor,
                    ButtonManager &buttons, BleGamepad &gamepad,
                    F1Telemetry *telemetry, WifiSetup *wifi)
{
  _store = &store;
  _settings = &settings;
  _sensor = &sensor;
  _buttons = &buttons;
  _gamepad = &gamepad;
  _telemetry = telemetry;
  _wifi = wifi;

  Serial.println();
  Serial.printf("ARC-Racer Wheel firmware v%s\n", ARC_FIRMWARE_VERSION);
  Serial.printf("BLE name: %s\n", GAMEPAD_NAME);
  Serial.println("Type 'help' for commands.");
}

void Console::poll()
{
  while (Serial.available() > 0)
  {
    char c = (char)Serial.read();

    if (c == '\r')
      continue;

    if (c == '\n')
    {
      _line.trim();
      if (_line.length() > 0)
        handleLine(_line);
      _line = "";
      continue;
    }

    if (c >= 32 && c <= 126 && _line.length() < MAX_LINE_LENGTH)
      _line += c;
  }

  if (_stream && (uint32_t)(millis() - _lastStreamMs) >= 500)
  {
    _lastStreamMs = millis();
    printStream();
  }
}

void Console::handleLine(String line)
{
  int space = line.indexOf(' ');
  String command = space < 0 ? line : line.substring(0, space);
  String args = space < 0 ? String() : line.substring(space + 1);
  command.toLowerCase();
  args.trim();

  if (command == "help" || command == "?")
  {
    printHelp();
    return;
  }

  if (command == "status")
  {
    printStatus();
    return;
  }

  if (command == "version")
  {
    Serial.printf("ARC-Racer Wheel v%s\n", ARC_FIRMWARE_VERSION);
    return;
  }

  if (command == "center" || command == "cal")
  {
    if (!_sensor->present())
    {
      printErr("encoder not responding - check I2C wiring");
      return;
    }
    uint16_t raw = _sensor->recenter();
    _settings->centerRaw = raw;
    _settings->centerValid = true;
    _store->save(*_settings);
    _sensor->applySettings(*_settings);
    Serial.printf("OK centre set: raw=%u\n", (unsigned)raw);
    return;
  }

  if (command == "range")
  {
    long value = 0;
    if (!parseLong(args, value) || value < MIN_STEERING_RANGE_DEG || value > MAX_STEERING_RANGE_DEG)
    {
      Serial.printf("ERR range must be %d..%d degrees\n", MIN_STEERING_RANGE_DEG, MAX_STEERING_RANGE_DEG);
      return;
    }
    _settings->rangeDeg = (uint16_t)value;
    _sensor->applySettings(*_settings);
    _store->save(*_settings);
    Serial.printf("OK range=%ld degrees\n", value);
    return;
  }

  if (command == "invert")
  {
    long value = 0;
    if (!parseLong(args, value) || (value != 0 && value != 1))
    {
      printErr("use: invert 0|1");
      return;
    }
    _settings->invert = value != 0;
    _sensor->applySettings(*_settings);
    _store->save(*_settings);
    Serial.printf("OK invert=%ld\n", value);
    return;
  }

  if (command == "deadzone" || command == "dead")
  {
    float value = 0.0f;
    if (!parseFloat(args, value) || value < 0.0f || value > 45.0f)
    {
      printErr("use: deadzone 0..45 (degrees)");
      return;
    }
    _settings->deadzoneDeg = value;
    _sensor->applySettings(*_settings);
    _store->save(*_settings);
    Serial.printf("OK deadzone=%.2f degrees\n", value);
    return;
  }

  if (command == "map")
  {
    int mapSpace = args.indexOf(' ');
    if (mapSpace < 0)
    {
      printErr("use: map <physical 1..6> <hid 1..N>");
      return;
    }

    long physical = 0;
    long hid = 0;
    if (!parseLong(args.substring(0, mapSpace), physical) ||
        !parseLong(args.substring(mapSpace + 1), hid) ||
        physical < 1 || physical > BUTTON_COUNT ||
        hid < 1 || hid > GAMEPAD_MAX_BUTTONS)
    {
      Serial.printf("ERR use: map 1..%d 1..%d\n", BUTTON_COUNT, GAMEPAD_MAX_BUTTONS);
      return;
    }

    if (!_buttons->setMapping((uint8_t)(physical - 1), (uint8_t)hid))
    {
      printErr("mapping rejected");
      return;
    }

    _settings->buttonMap[physical - 1] = (uint8_t)hid;
    _store->save(*_settings);
    Serial.printf("OK %s now sends HID button %ld\n",
                  ButtonManager::name((uint8_t)(physical - 1)), hid);
    return;
  }

  if (command == "mapdefault")
  {
    Settings fresh = _store->defaults();
    for (uint8_t i = 0; i < BUTTON_COUNT; ++i)
      _settings->buttonMap[i] = fresh.buttonMap[i];
    _buttons->applySettings(*_settings);
    _store->save(*_settings);
    printOk("default button mapping restored");
    return;
  }

  if (command == "stream")
  {
    args.toLowerCase();
    if (args == "on" || args == "1")
      _stream = true;
    else if (args == "off" || args == "0")
      _stream = false;
    else
    {
      printErr("use: stream on|off");
      return;
    }
    Serial.printf("OK stream %s\n", _stream ? "on" : "off");
    return;
  }

  if (command == "wifi")
  {
#if ARC_F1_TELEMETRY
    if (_wifi == nullptr)
    {
      printErr("Wi-Fi support is not available");
      return;
    }

    args.toLowerCase();
    if (args.isEmpty() || args == "status")
    {
      printWifiStatus();
      return;
    }
    if (args == "reset" || args == "forget")
    {
      _wifi->reset();
      printOk("Wi-Fi credentials cleared; setup portal started");
      return;
    }
    if (args == "retry")
    {
      _wifi->retry();
      printOk("retrying saved Wi-Fi network");
      return;
    }

    printErr("use: wifi [status|retry|reset]");
#else
    printErr("Wi-Fi support is disabled in this build");
#endif
    return;
  }

  if (command == "f1" || command == "telemetry")
  {
#if ARC_F1_TELEMETRY
    if (_telemetry == nullptr)
    {
      printErr("F1 telemetry support is not available");
      return;
    }
    printF1Status();
#else
    printErr("F1 telemetry is disabled in this build");
#endif
    return;
  }

  if (command == "save")
  {
    if (_store->save(*_settings))
      printOk("settings saved to NVS");
    else
      printErr("NVS save failed");
    return;
  }

  if (command == "reset")
  {
    _store->reset(*_settings);
    _sensor->applySettings(*_settings);
    _buttons->applySettings(*_settings);

    if (_sensor->present())
    {
      _settings->centerRaw = _sensor->recenter();
      _settings->centerValid = true;
      _store->save(*_settings);
    }

    printOk("settings reset to defaults");
    printStatus();
    return;
  }

  if (command == "pair")
  {
    _gamepad->enterPairingMode();
    printOk("pairing mode requested");
    return;
  }

  if (command == "forget" || command == "unpair")
  {
    if (_gamepad->deleteAllBonds())
      printOk("stored BLE bonds deleted");
    else
      printErr("could not delete BLE bonds");
    return;
  }

  Serial.printf("ERR unknown command: %s (type 'help')\n", command.c_str());
}

void Console::printStatus()
{
  Serial.println();
  Serial.printf("ARC-Racer Wheel v%s\n", ARC_FIRMWARE_VERSION);
  Serial.printf("BLE       : %s  (%s)\n",
                _gamepad->isConnected() ? "connected" : "advertising",
                GAMEPAD_NAME);
#if ARC_GAMEPAD_XINPUT
  Serial.println("HID mode  : XInput / Xbox-compatible");
#else
  Serial.println("HID mode  : Generic gamepad + steering axis");
#endif
  Serial.printf("Encoder   : %s", _sensor->present() ? "OK" : "MISSING");
  if (_sensor->present())
  {
    Serial.printf("  magnet=%s (status=0x%02X)",
                  _sensor->magnetOk() ? "OK" : "CHECK",
                  (unsigned)_sensor->magnetStatus());
  }
  Serial.println();

  Serial.printf("Raw/center: %u / %u\n",
                (unsigned)_sensor->raw(), (unsigned)_sensor->centerRaw());
  Serial.printf("Steering  : %.2f deg  HID=%d\n",
                _sensor->angleDeg(), (int)_sensor->steeringValue());
  Serial.printf("Range     : %u deg  invert=%d  deadzone=%.2f deg\n",
                (unsigned)_sensor->rangeDeg(), _sensor->invert() ? 1 : 0,
                _sensor->deadzoneDeg());

  Serial.print("Buttons   :");
  for (uint8_t i = 0; i < BUTTON_COUNT; ++i)
  {
    Serial.printf(" %s=%u%s", ButtonManager::name(i),
                  (unsigned)_buttons->hidFor(i),
                  _buttons->pressed(i) ? "*" : "");
  }
  Serial.println();

  char mask[BUTTON_COUNT + 1];
  makeButtonMaskText(mask, sizeof(mask), _buttons->pressedMask());
  Serial.printf("Pressed   : %s\n", mask);

#if ARC_F1_TELEMETRY
  if (_wifi != nullptr)
  {
    const WifiStatus &w = _wifi->status();
    Serial.printf("Wi-Fi     : %s  ssid=%s  IP=%s  RSSI=%d dBm\n",
                  _wifi->modeText(),
                  w.ssid[0] != '\0' ? w.ssid : "-",
                  w.ip[0] != '\0' ? w.ip : "-",
                  (int)w.rssi);
    if (w.portalActive)
      Serial.printf("Setup AP  : %s  http://%s/\n", F1_WIFI_AP_SSID,
                    w.apIp[0] != '\0' ? w.apIp : "192.168.4.1");
  }

  if (_telemetry != nullptr)
  {
    const F1TelemetryState &t = _telemetry->state();
    Serial.printf("F1 UDP    : %s  port=%u  format=%u  player=%u  packets=%u\n",
                  t.active ? "receiving" : "waiting",
                  (unsigned)_telemetry->port(),
                  (unsigned)t.packetFormat,
                  (unsigned)t.playerIndex,
                  (unsigned)t.packets);
  }
#endif
}

void Console::printHelp()
{
  Serial.println();
  Serial.println("Commands:");
  Serial.println("  help                     show this list");
  Serial.println("  status                   show live diagnostics");
  Serial.println("  center                   set the current wheel position as centre");
  Serial.println("  range <90..3600>         set total lock-to-lock range in degrees");
  Serial.println("  invert <0|1>             reverse steering direction");
  Serial.println("  deadzone <0..45>         centre dead zone in degrees");
  Serial.println("  map <1..6> <1..N>        remap a physical button to a HID button");
  Serial.println("  mapdefault               restore the default button mapping");
  Serial.println("  stream on|off            continuous angle/button telemetry");
#if ARC_F1_TELEMETRY
  Serial.println("  wifi [status|retry|reset] Wi-Fi link and captive portal");
  Serial.println("  f1                       F1 telemetry diagnostics");
#endif
  Serial.println("  save                     save settings to NVS");
  Serial.println("  reset                    restore defaults and re-centre");
  Serial.println("  pair                     force BLE pairing mode");
  Serial.println("  forget                   delete stored BLE bonds");
  Serial.println("  version                  print firmware version");
  Serial.println();
}

void Console::printWifiStatus()
{
#if ARC_F1_TELEMETRY
  if (_wifi == nullptr)
  {
    printErr("Wi-Fi support is not available");
    return;
  }

  const WifiStatus &w = _wifi->status();
  Serial.println();
  Serial.printf("Wi-Fi mode : %s\n", _wifi->modeText());
  Serial.printf("Credentials: %s\n", w.hasCredentials ? "saved" : "none");
  Serial.printf("Network    : %s\n", w.ssid[0] != '\0' ? w.ssid : "-");
  Serial.printf("IP address : %s\n", w.ip[0] != '\0' ? w.ip : "-");
  Serial.printf("RSSI       : %d dBm\n", (int)w.rssi);
  Serial.printf("Setup AP   : %s  http://%s/\n",
                w.portalActive ? F1_WIFI_AP_SSID : "closed",
                w.apIp[0] != '\0' ? w.apIp : "192.168.4.1");
#endif
}

void Console::printF1Status()
{
#if ARC_F1_TELEMETRY
  if (_telemetry == nullptr)
  {
    printErr("F1 telemetry support is not available");
    return;
  }

  const F1TelemetryState &t = _telemetry->state();
  const uint32_t now = millis();

  Serial.println();
  Serial.printf("UDP port   : %u  (%s)\n", (unsigned)_telemetry->port(),
                _telemetry->started() ? "listening" : "not bound");
  Serial.printf("State      : %s  format=%u  player=%u\n",
                t.active ? "receiving" : "waiting",
                (unsigned)t.packetFormat,
                (unsigned)t.playerIndex);
  Serial.printf("Packets    : %u received, %u valid\n",
                (unsigned)t.packets, (unsigned)t.validPackets);
  if (t.packets > 0)
    Serial.printf("Last packet: id=%u  size=%u  age=%u ms\n",
                  (unsigned)t.lastPacketId,
                  (unsigned)t.lastPacketSize,
                  (unsigned)(now - t.lastPacketMs));
  else
    Serial.println("Last packet: none");

  Serial.printf("Lap        : %u  time=%u ms  last=%u ms  position=%u\n",
                (unsigned)t.currentLap,
                (unsigned)t.currentLapTimeMs,
                (unsigned)t.lastLapTimeMs,
                (unsigned)t.position);
  Serial.printf("Car        : gear=%d  speed=%u km/h  rpm=%u\n",
                (int)t.gear, (unsigned)t.speedKph, (unsigned)t.rpm);
#endif
}

void Console::printStream()
{
  char mask[BUTTON_COUNT + 1];
  makeButtonMaskText(mask, sizeof(mask), _buttons->pressedMask());

  Serial.printf("ANG=%7.2f RAW=%4u BTN=%s BLE=%d\n",
                _sensor->angleDeg(),
                (unsigned)_sensor->raw(),
                mask,
                _gamepad->isConnected() ? 1 : 0);
}

void Console::printOk(const char *message)
{
  Serial.printf("OK %s\n", message);
}

void Console::printErr(const char *message)
{
  Serial.printf("ERR %s\n", message);
}
