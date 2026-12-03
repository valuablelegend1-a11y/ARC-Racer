/*
 * Small, dependency-free data structures shared by the F1 telemetry parser,
 * the Wi-Fi setup code, the LCD dashboard, and the serial console.
 *
 * Keeping these in their own header means WheelDisplay can be built with or
 * without ARC_F1_TELEMETRY without pulling in the Wi-Fi stack.
 */
#pragma once

#include <Arduino.h>

struct F1TelemetryState
{
  bool active = false;       // true while fresh lap + car telemetry are arriving
  bool haveLap = false;
  bool haveTelemetry = false;

  uint16_t packetFormat = 0; // 2025 or 2026
  uint8_t playerIndex = 0;
  uint8_t lastPacketId = 0;
  uint16_t lastPacketSize = 0;

  uint32_t packets = 0;       // every UDP datagram received on the telemetry port
  uint32_t validPackets = 0;  // packets that matched a supported F1 layout
  uint32_t lastPacketMs = 0;

  uint32_t currentLapTimeMs = 0;
  uint32_t lastLapTimeMs = 0;
  uint8_t currentLap = 0;
  uint8_t position = 0;

  uint16_t speedKph = 0;
  int8_t gear = 0;            // -1 = reverse, 0 = neutral, 1..8 = forward gears
  uint16_t rpm = 0;
};

struct WifiStatus
{
  bool connected = false;
  bool connecting = false;
  bool portalActive = false;
  bool hasCredentials = false;

  int16_t rssi = 0;
  char ip[16] = {0};
  char apIp[16] = {0};
  char ssid[33] = {0};
};
