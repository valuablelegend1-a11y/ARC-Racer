#include "F1Telemetry.h"

#if ARC_F1_TELEMETRY

namespace
{
// Packet header is identical in the 2025 and 2026 formats.
constexpr size_t HEADER_SIZE = 29;
constexpr uint8_t PACKET_ID_LAP_DATA = 2;
constexpr uint8_t PACKET_ID_CAR_TELEMETRY = 6;

constexpr size_t LAP_SLOT_SIZE = 57; // same in 2025 and 2026
constexpr size_t LAP_PACKET_2025 = 1285;
constexpr size_t LAP_PACKET_2026 = 1399;

constexpr size_t TELEMETRY_SLOT_2025 = 60;
constexpr size_t TELEMETRY_SLOT_2026 = 59; // engine temperature is one byte
constexpr size_t TELEMETRY_PACKET_2025 = 1352;
constexpr size_t TELEMETRY_PACKET_2026 = 1448;

constexpr uint8_t MAX_CARS_2025 = 22;
constexpr uint8_t MAX_CARS_2026 = 24;

// LapData field offsets inside one car slot.
constexpr size_t LAP_LAST_LAP_TIME = 0;
constexpr size_t LAP_CURRENT_LAP_TIME = 4;
constexpr size_t LAP_POSITION = 32;
constexpr size_t LAP_CURRENT_LAP = 33;

// CarTelemetry field offsets inside one car slot.
constexpr size_t TELEMETRY_SPEED = 0;
constexpr size_t TELEMETRY_GEAR = 15;
constexpr size_t TELEMETRY_RPM = 16;
constexpr size_t TELEMETRY_MIN_BYTES = 18;

constexpr uint8_t MAX_PACKETS_PER_UPDATE = 16;
} // namespace

bool F1Telemetry::begin(uint16_t port)
{
  _port = port;
  _started = _udp.begin(_port);
  if (_started)
    Serial.printf("F1 UDP: listening on port %u\n", (unsigned)_port);
  else
    Serial.printf("F1 UDP: could not bind port %u\n", (unsigned)_port);
  return _started;
}

void F1Telemetry::update()
{
  // Drain a bounded number of datagrams so the rest of the wheel loop still
  // runs even if the game bursts several packet types at once.
  for (uint8_t i = 0; i < MAX_PACKETS_PER_UPDATE; ++i)
  {
    const int packetSize = _udp.parsePacket();
    if (packetSize <= 0)
      break;

    const int read = _udp.read(_buffer, sizeof(_buffer));
    if (read <= 0)
      continue;

    _state.packets++;
    _state.lastPacketSize = (uint16_t)read;
    handlePacket(_buffer, (size_t)read);
  }

  expireIfStale(millis());
}

void F1Telemetry::handlePacket(const uint8_t *data, size_t len)
{
  if (len < HEADER_SIZE)
    return;

  const uint16_t format = readU16(data);
  if (format != 2025 && format != 2026)
    return;

  const uint8_t packetId = data[6];
  const uint8_t playerIndex = data[27];
  const bool is2026 = (format == 2026);

  if (packetId == PACKET_ID_LAP_DATA)
  {
    const size_t expected = is2026 ? LAP_PACKET_2026 : LAP_PACKET_2025;
    const uint8_t maxCars = is2026 ? MAX_CARS_2026 : MAX_CARS_2025;
    if (len != expected || playerIndex >= maxCars)
      return;

    const size_t slot = HEADER_SIZE + (size_t)playerIndex * LAP_SLOT_SIZE;
    if (slot + LAP_SLOT_SIZE > len)
      return;

    _state.lastLapTimeMs = readU32(data + slot + LAP_LAST_LAP_TIME);
    _state.currentLapTimeMs = readU32(data + slot + LAP_CURRENT_LAP_TIME);
    _state.position = data[slot + LAP_POSITION];
    _state.currentLap = data[slot + LAP_CURRENT_LAP];
    _state.haveLap = true;
  }
  else if (packetId == PACKET_ID_CAR_TELEMETRY)
  {
    const size_t slotSize = is2026 ? TELEMETRY_SLOT_2026 : TELEMETRY_SLOT_2025;
    const size_t expected = is2026 ? TELEMETRY_PACKET_2026 : TELEMETRY_PACKET_2025;
    const uint8_t maxCars = is2026 ? MAX_CARS_2026 : MAX_CARS_2025;
    if (len != expected || playerIndex >= maxCars)
      return;

    const size_t slot = HEADER_SIZE + (size_t)playerIndex * slotSize;
    if (slot + TELEMETRY_MIN_BYTES > len)
      return;

    _state.speedKph = readU16(data + slot + TELEMETRY_SPEED);
    _state.gear = (int8_t)data[slot + TELEMETRY_GEAR];
    _state.rpm = readU16(data + slot + TELEMETRY_RPM);
    _state.haveTelemetry = true;
  }
  else
  {
    return;
  }

  _state.packetFormat = format;
  _state.playerIndex = playerIndex;
  _state.lastPacketId = packetId;
  _state.lastPacketMs = millis();
  _state.validPackets++;

  // Only show the dashboard once we have both halves of the data.
  _state.active = _state.haveLap && _state.haveTelemetry;
}

void F1Telemetry::expireIfStale(uint32_t now)
{
  if (!_state.active)
    return;

  if ((uint32_t)(now - _state.lastPacketMs) > F1_TELEMETRY_TIMEOUT_MS)
  {
    _state.active = false;
    _state.haveLap = false;
    _state.haveTelemetry = false;
  }
}

uint16_t F1Telemetry::readU16(const uint8_t *p)
{
  return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

uint32_t F1Telemetry::readU32(const uint8_t *p)
{
  return (uint32_t)p[0] |
         ((uint32_t)p[1] << 8) |
         ((uint32_t)p[2] << 16) |
         ((uint32_t)p[3] << 24);
}

#endif // ARC_F1_TELEMETRY
