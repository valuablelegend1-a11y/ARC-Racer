/*
 * ARC-Racer sim wheel firmware - compile-time configuration.
 *
 * Everything in this file is safe to edit.  If you change a pin, also update
 * the wiring table in Code/WIRING.md.
 */
#pragma once

#include <Arduino.h>

// ---------------------------------------------------------------------------
// Firmware identity
// ---------------------------------------------------------------------------
#define ARC_FIRMWARE_VERSION "1.1.0"

// ---------------------------------------------------------------------------
// Feature selection
// ---------------------------------------------------------------------------
// 0 = no LCD
// 1 = 16-pin HD44780 LCD wired in 4-bit parallel mode (default)
// 2 = 16x2 LCD with a PCF8574 I2C backpack
#define DISPLAY_NONE 0
#define DISPLAY_PARALLEL 1
#define DISPLAY_I2C 2

#ifndef ARC_DISPLAY_DRIVER
#define ARC_DISPLAY_DRIVER DISPLAY_PARALLEL
#endif

// 1 = present the wheel as an Xbox-compatible XInput controller
// 0 = present the wheel as a generic BLE gamepad with a real steering axis
//     (recommended for Assetto Corsa, rFactor, BeamNG, etc.)
#ifndef ARC_GAMEPAD_XINPUT
#define ARC_GAMEPAD_XINPUT 0
#endif

#if ARC_GAMEPAD_XINPUT
#define GAMEPAD_MAX_BUTTONS 11
#else
#define GAMEPAD_MAX_BUTTONS 16
#endif

// ---------------------------------------------------------------------------
// F1 25 / 2026 Season Pack telemetry over Wi-Fi
// ---------------------------------------------------------------------------
// 1 = receive F1 telemetry over Wi-Fi and show the lap dash on the LCD
// 0 = BLE-only build (smaller; no Wi-Fi stack or captive portal)
#ifndef ARC_F1_TELEMETRY
#define ARC_F1_TELEMETRY 1
#endif

#if ARC_F1_TELEMETRY
// F1 25 sends UDP telemetry to this port by default.
#define F1_UDP_PORT 20777

// Largest supported telemetry packet (2026 CarTelemetry is 1448 bytes).
#define F1_MAX_PACKET_SIZE 1600

// Stop showing live data if no valid packet arrives for this long.
#define F1_TELEMETRY_TIMEOUT_MS 3000

// How long to try a saved Wi-Fi network before opening the setup portal.
#define F1_WIFI_CONNECT_TIMEOUT_MS 20000

// Keep the setup portal alive briefly after a successful connection so the
// browser can show the result.
#define F1_WIFI_PORTAL_LINGER_MS 5000

// Open captive-portal SSID used for first-time Wi-Fi setup.
#define F1_WIFI_AP_SSID "ARC-Racer-Setup"
#define F1_WIFI_HOSTNAME "arc-racer"

// How long the status LED inverts for each detected gear change.
#define F1_SHIFT_BLINK_MS 180
#endif

// ---------------------------------------------------------------------------
// I2C bus (AS5600 magnetic encoder, and optional I2C LCD backpack)
// ---------------------------------------------------------------------------
#define PIN_I2C_SDA 21
#define PIN_I2C_SCL 22
#define I2C_CLOCK_HZ 400000

// AS5600 12-bit magnetic rotary encoder (fixed I2C address 0x36)
#define AS5600_ADDRESS 0x36
#define AS5600_REG_RAW_ANGLE 0x0C
#define AS5600_REG_STATUS 0x0B

// Number of encoder turns per one turn of the steering wheel.
// 1.0 for a magnet mounted directly on the steering shaft.
// Set to 2.0 if the encoder is on a 2:1 geared/belted shaft.
#define ENCODER_TURNS_PER_WHEEL_TURN 1.0f

// How often the encoder is sampled and the smoothing factor (0..1).
// Higher alpha = less smoothing but slightly more jitter.
#define ENCODER_POLL_MS 4
#define ENCODER_FILTER_ALPHA 0.50f

// ---------------------------------------------------------------------------
// Buttons / paddle shifters
// ---------------------------------------------------------------------------
// Each switch is a 3-pin limit switch.  Wire COM to GND and NO to the GPIO.
// The ESP32 enables the internal pull-up, so the input reads LOW when pressed.
#define BUTTON_ACTIVE_LOW 1
#define BUTTON_DEBOUNCE_MS 6

struct ButtonConfig
{
  uint8_t pin;
  const char *name;
  uint8_t defaultHidButton; // 1-based HID button number
};

#define BUTTON_COUNT 6

// Four face buttons plus two rear paddle shifters.
const ButtonConfig BUTTONS[BUTTON_COUNT] = {
    {32, "BTN1", 1},       // face button 1
    {33, "BTN2", 2},       // face button 2
    {25, "BTN3", 3},       // face button 3
    {26, "BTN4", 4},       // face button 4
    {27, "PADDLE_UP", 5},  // right / upshift paddle
    {14, "PADDLE_DN", 6},  // left / downshift paddle
};

// ---------------------------------------------------------------------------
// Status LED
// ---------------------------------------------------------------------------
// GPIO2 is the built-in LED on most ESP32 DevKit / WROOM-32 boards.
#define PIN_STATUS_LED 2
#define LED_ACTIVE_HIGH 1

// ---------------------------------------------------------------------------
// 16-pin LCD, 4-bit parallel wiring (default)
// ---------------------------------------------------------------------------
#define LCD_COLS 16
#define LCD_ROWS 2

#define PIN_LCD_RS 4
#define PIN_LCD_EN 16
#define PIN_LCD_D4 17
#define PIN_LCD_D5 18
#define PIN_LCD_D6 19
#define PIN_LCD_D7 23

// ---------------------------------------------------------------------------
// I2C LCD backpack (optional)
// ---------------------------------------------------------------------------
#define LCD_I2C_ADDRESS 0x27 // change to 0x3F if your backpack uses that address
#define LCD_I2C_COLS 16
#define LCD_I2C_ROWS 2

// ---------------------------------------------------------------------------
// BLE gamepad / steering defaults
// ---------------------------------------------------------------------------
#define GAMEPAD_NAME "ARC-Racer Wheel"
#define GAMEPAD_MANUFACTURER "ARC-Racer"

#define DEFAULT_STEERING_RANGE_DEG 900
#define DEFAULT_STEERING_INVERT 0
#define DEFAULT_CENTER_DEADZONE_DEG 0.5f

// Minimum / maximum allowed steering lock (degrees of wheel rotation).
#define MIN_STEERING_RANGE_DEG 90
#define MAX_STEERING_RANGE_DEG 3600

// How often a HID report is sent while a host is connected.
#define REPORT_INTERVAL_MS 10

// Serial console speed.  The ESP32 prints diagnostics here as well.
#define SERIAL_BAUD 115200
