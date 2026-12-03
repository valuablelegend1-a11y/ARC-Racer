/*
 * F1 25 / F1 25: 2026 Season Pack UDP telemetry receiver.
 *
 * The game sends telemetry directly to this ESP32 on UDP port 20777.  We only
 * need two packet types:
 *   packet 2 (LapData)      - current lap, lap time, race position
 *   packet 6 (CarTelemetry) - speed, gear, engine RPM
 *
 * Both the 2025 (22 cars) and 2026 Season Pack (24 cars) layouts are accepted.
 * The packet format is read from every header, so no compile-time selection is
 * needed.
 */
#pragma once

#include "Config.h"

#if ARC_F1_TELEMETRY

#include <Arduino.h>
#include <WiFiUdp.h>
#include "TelemetryData.h"

class F1Telemetry
{
public:
  bool begin(uint16_t port = F1_UDP_PORT);
  void update();

  const F1TelemetryState &state() const { return _state; }
  uint16_t port() const { return _port; }
  bool started() const { return _started; }

private:
  void handlePacket(const uint8_t *data, size_t len);
  void expireIfStale(uint32_t now);

  static uint16_t readU16(const uint8_t *p);
  static uint32_t readU32(const uint8_t *p);

  WiFiUDP _udp;
  F1TelemetryState _state;
  uint16_t _port = F1_UDP_PORT;
  bool _started = false;

  // Large enough for the largest 2025/2026 packet (1448 bytes).
  uint8_t _buffer[F1_MAX_PACKET_SIZE];
};

#endif // ARC_F1_TELEMETRY
