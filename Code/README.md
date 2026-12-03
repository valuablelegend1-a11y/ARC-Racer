# ARC-Racer Sim Wheel Firmware

Firmware for a DIY BLE sim-racing wheel built around an **ESP32-WROOM-32**,
an **AS5600 magnetic rotary encoder**, **four face buttons**, **two rear paddle
shifters**, an optional **16x2 character LCD**, and a single status LED.

The wheel presents itself to a PC as a Bluetooth LE HID gamepad. Steering is
sent on the normal **X axis** and on the HID **Steering** simulation control, so
it can be bound in games that expect either a wheel axis or a gamepad axis.

> This firmware is **BLE only**. The ESP32-WROOM-32 has no native USB HID
> peripheral, so there is no USB cable mode. Pair over Bluetooth instead.

---

## Features

- **AS5600 magnetic encoder** on I2C with wrap counting, so steering ranges
  beyond 360 degrees (up to 3600 degrees) work correctly.
- **6 debounced switch inputs** (4 face buttons + 2 paddles) using 3-pin limit
  switches wired COM-to-GND / NO-to-GPIO.
- **BLE HID gamepad** with 16 buttons, an X axis, and the HID steering control.
- **Optional Xbox/XInput presentation** build for games that only understand
  Xbox controllers.
- **Optional 16x2 LCD** in 4-bit parallel mode (default), I2C backpack mode, or
  no display at all.
- **Status LED** with connected / advertising / fault patterns.
- **Settings stored in NVS** (centre, range, invert, dead zone, button map).
- **Serial console** for calibration, remapping, diagnostics, and telemetry.
- **Automatic first-boot centring** when no saved centre exists.

---

## Bill of Materials

| Qty | Part | Notes |
| --- | --- | --- |
| 1 | ESP32-WROOM-32 dev board | 4 MB flash recommended; `esp32dev` board definition |
| 1 | AS5600 magnetic encoder module | I2C, fixed address `0x36` |
| 1 | Diametric magnet | Usually supplied with the AS5600 module |
| 4 | 3-pin limit switches / buttons | Face buttons; COM + NO used |
| 2 | 3-pin limit switches | Rear paddle shifters; COM + NO used |
| 1 | 16x2 HD44780 LCD | Optional; 16-pin parallel or PCF8574 I2C backpack |
| 1 | 10k contrast potentiometer | Usually built into the LCD module |
| 1 | LED + 330 ohm resistor | Optional; the dev board LED on GPIO2 can be used |
| 1 | 5 V supply | USB or a stable 5 V source |
| - | Hook-up wire, connector housings | Keep encoder wiring short and shielded if possible |

---

## Pin Map (defaults)

| Function | ESP32 pin | Notes |
| --- | --- | --- |
| AS5600 SDA | GPIO21 | 3.3 V I2C, 400 kHz |
| AS5600 SCL | GPIO22 | 3.3 V I2C, 400 kHz |
| Face button 1 | GPIO32 | COM to GND, NO to GPIO, internal pull-up |
| Face button 2 | GPIO33 | COM to GND, NO to GPIO, internal pull-up |
| Face button 3 | GPIO25 | COM to GND, NO to GPIO, internal pull-up |
| Face button 4 | GPIO26 | COM to GND, NO to GPIO, internal pull-up |
| Paddle up / right | GPIO27 | COM to GND, NO to GPIO, internal pull-up |
| Paddle down / left | GPIO14 | COM to GND, NO to GPIO, internal pull-up |
| Status LED | GPIO2 | Onboard LED on most dev boards; active high |
| LCD RS | GPIO4 | Parallel LCD only |
| LCD EN | GPIO16 | Parallel LCD only |
| LCD D4 | GPIO17 | Parallel LCD only |
| LCD D5 | GPIO18 | Parallel LCD only |
| LCD D6 | GPIO19 | Parallel LCD only |
| LCD D7 | GPIO23 | Parallel LCD only |
| LCD I2C SDA/SCL | GPIO21/GPIO22 | Shared with the AS5600 |

All pin assignments live in [`include/Config.h`](include/Config.h). If you
change them, update [`WIRING.md`](WIRING.md) as well.

See [`WIRING.md`](WIRING.md) for the full connector-by-connector wiring,
including the 16-pin LCD pinout and power warnings.

---

## Build and Flash with PlatformIO

### Prerequisites

1. Install [Visual Studio Code](https://code.visualstudio.com/).
2. Install the **PlatformIO IDE** extension.
3. Connect the ESP32 with a data-capable USB cable.

### Build and upload the default firmware

Open the `Code` folder in VS Code (or use a terminal in this folder):

```bash
pio run                 # build the default environment (generic + parallel LCD)
pio run -t upload       # flash it
pio device monitor      # 115200 baud serial console
```

If the board does not enter the bootloader automatically, hold **BOOT**, tap
**EN/RST**, then release **BOOT** and run the upload again.

### Build environments

| Environment | Display | HID mode | Use |
| --- | --- | --- | --- |
| `esp32dev` | 16-pin parallel LCD | Generic gamepad + steering | Default / recommended for most sims |
| `esp32dev_nolcd` | None | Generic gamepad + steering | Smallest build, no display |
| `esp32dev_i2clcd` | PCF8574 I2C backpack | Generic gamepad + steering | Fewer wires |
| `esp32dev_xinput` | 16-pin parallel LCD | Xbox / XInput | Games that only see Xbox controllers |

```bash
pio run -e esp32dev_nolcd
pio run -e esp32dev_nolcd -t upload
```

### Prebuilt binaries

Ready-to-flash binaries are in [`firmware/`](firmware/):

| File | Description |
| --- | --- |
| `arc-racer-generic-parallel-lcd.bin` | Application image, generic HID, parallel LCD |
| `arc-racer-generic-nolcd.bin` | Application image, generic HID, no LCD |
| `arc-racer-generic-i2c-lcd.bin` | Application image, generic HID, I2C LCD |
| `arc-racer-xinput-parallel-lcd.bin` | Application image, XInput, parallel LCD |
| `factory-arc-racer-*.bin` | Complete 4 MB factory images (bootloader + partitions + app) |

Flash a **complete factory image** at offset `0x0`:

```bash
esptool.py --chip esp32 --baud 921600 write_flash 0x0 factory-arc-racer-generic-parallel-lcd.bin
```

Or flash just the **application** at offset `0x10000` (keeps the existing
bootloader and partition table):

```bash
esptool.py --chip esp32 --baud 921600 write_flash 0x10000 arc-racer-generic-parallel-lcd.bin
```

The factory images are padded to 4 MB and use the `huge_app.csv` partition
layout (3 MB application slot). Use a board with 4 MB of flash.

> Flashing an application or factory image does **not** erase the NVS settings
> partition. To wipe saved calibration and button mappings, erase the whole
> flash first: `esptool.py --chip esp32 erase_flash`.

---

## First Boot and Pairing

1. Power the wheel. With no host connected the status LED blinks slowly.
2. On the PC, open Bluetooth settings and add a device.
3. Select **`ARC-Racer Wheel`**.
4. The status LED turns solid when a host is connected.
5. Open the game's controller settings and bind steering to the **X axis** (or
   the **Steering** control, depending on the game).

Notes:

- Windows, macOS, and Linux all expose BLE gamepads, but some games only read
  XInput devices. If a game ignores the generic build, try the XInput build.
- Steam Input can help games that do not natively understand generic BLE
  gamepads.
- If the wheel stops appearing after a firmware change, run `forget` in the
  serial console (or remove the device in the OS) and pair again.

---

## Calibration

The firmware centres itself automatically on the first boot when no saved
centre exists. For best results, calibrate manually after the wheel is mounted:

1. Open the serial monitor at **115200 baud**.
2. Turn the wheel to the mechanical centre.
3. Send:

   ```text
   center
   range 900
   invert 0
   deadzone 0.5
   save
   ```

4. Check the result with `status` or turn on live telemetry with `stream on`.

- `range` is the **total lock-to-lock** travel in degrees. `900` is a common
  sim-racing value; the allowed range is `90..3600`.
- Use `invert 1` if the wheel steers the wrong way.
- `deadzone` is a small centre dead zone in degrees (`0..45`).
- `center` stores the current physical position as the centre.

The AS5600 sees one 360-degree revolution per mechanical turn by default. If
the encoder is geared or belt-driven, set `ENCODER_TURNS_PER_WHEEL_TURN` in
`Config.h` to the ratio and rebuild.

---

## Serial Console Commands

Connect at **115200 baud, 8-N-1** (for example with `pio device monitor`).

| Command | Description |
| --- | --- |
| `help` or `?` | Show the command list |
| `status` | Print encoder, steering, BLE, and button diagnostics |
| `center` or `cal` | Set the current wheel position as the centre |
| `range <90..3600>` | Set total lock-to-lock range in degrees |
| `invert <0\|1>` | Reverse the steering direction |
| `deadzone <0..45>` | Set the centre dead zone in degrees |
| `map <physical> <hid>` | Map physical button 1..6 to HID button 1..16 |
| `mapdefault` | Restore the default button mapping |
| `stream on\|off` | Continuous angle / raw / button telemetry |
| `save` | Save the current settings to NVS |
| `reset` | Restore defaults and re-centre |
| `pair` | Force BLE pairing mode |
| `forget` | Delete stored BLE bonds |
| `version` | Print the firmware version |

Settings changed with `center`, `range`, `invert`, `deadzone`, and `map` are
saved automatically.

### Button mapping

Defaults:

| Physical input | Default HID button |
| --- | --- |
| BTN1 (face 1) | 1 |
| BTN2 (face 2) | 2 |
| BTN3 (face 3) | 3 |
| BTN4 (face 4) | 4 |
| PADDLE_UP (right) | 5 |
| PADDLE_DN (left) | 6 |

Examples:

```text
map 1 9        # physical face button 1 now sends HID button 9
map 6 5        # paddle down now sends the same HID button as paddle up
mapdefault     # restore buttons 1..6
```

Two physical switches may share one HID button; the firmware uses reference
counting so the shared button is only released when both switches are up.

---

## Display

The default build drives a bare **16-pin HD44780-compatible 16x2 LCD** in
4-bit parallel mode using the pins in the table above.

- Normal screen: BLE state, configured range, live angle, and a `0/1` bar for
  the six physical inputs.
- Fault screens: `ENC:I2C ERROR` or `ENC:NO MAGNET`.
- Splash screen for the first 1.5 seconds after boot.

For a **PCF8574 I2C backpack**, build `esp32dev_i2clcd`. The default address is
`0x27`; change `LCD_I2C_ADDRESS` in `Config.h` to `0x3F` if needed.

For **no LCD**, build `esp32dev_nolcd`; the display code is compiled out.

---

## Status LED

| Pattern | Meaning |
| --- | --- |
| Solid on | Connected to a BLE host |
| Slow blink (1 Hz) | Advertising, waiting for a host |
| Fast blink (5 Hz) | AS5600 missing or magnet out of range |
| Off | Boot / no power |

If your board's LED is active low, set `LED_ACTIVE_HIGH` to `0` in `Config.h`.

---

## Troubleshooting

**`AS5600 encoder: NOT FOUND`**
- Check 3.3 V and GND at the encoder.
- Confirm SDA is on GPIO21 and SCL on GPIO22.
- Keep the encoder wires short; long unshielded wires cause I2C errors.
- Run an I2C scan if you have another tool; the address must be `0x36`.

**`Magnet: CHECK` / `ENC:NO MAGNET`**
- The magnet must be a **diametric** magnet centred on the shaft axis.
- Air gap is typically **0.5-3 mm**; the AS5600 status bits report too weak or
  too strong fields.
- Make sure the magnet rotates with the steering shaft and does not wobble.

**Steering direction is reversed**
- Send `invert 1`, then `save`. Use `invert 0` to switch back.

**Steering does not reach full lock**
- Check `range` matches the mechanical lock-to-lock travel.
- The firmware clips at the configured range; values above `3600` are rejected.

**Game does not see the wheel**
- Pair the device in the OS Bluetooth settings first.
- Try the XInput build for Xbox-only games.
- Use Steam Input or the game's own controller configuration to bind the X axis.
- Run `forget`, remove the device in the OS, reboot the ESP32, and pair again.

**LCD is blank**
- Adjust the contrast potentiometer.
- Check the backlight supply and the A/K pins.
- For parallel mode, confirm RS/EN/D4-D7 match the pin table.
- For I2C mode, confirm the backpack address (`0x27` or `0x3F`).

**Buttons stick or double-trigger**
- Wire **COM to GND** and **NO to the GPIO**; the firmware uses pull-ups and
  active-low logic.
- Check for solder bridges and use the `status` command to watch the inputs.
- Increase `BUTTON_DEBOUNCE_MS` in `Config.h` if your switches are noisy.

**Upload fails**
- Hold **BOOT**, tap **EN/RST**, release **BOOT**, and retry.
- Use a data-capable USB cable and a USB port that can supply enough current.

---

## Repository Layout

```text
Code/
  platformio.ini          PlatformIO environments and dependencies
  include/                Public headers and Config.h
  src/                    Firmware sources
  firmware/               Prebuilt application and factory binaries
  README.md               This file
  WIRING.md               Detailed wiring and power notes
```

---

## Notes and Limits

- **BLE only**: no USB HID on the ESP32-WROOM-32.
- **3.3 V logic**: never feed 5 V into a GPIO.
- The generic build exposes both an X axis and the HID steering control. Some
  games only read one of them; bind whichever appears in the game.
- The AS5600 is an absolute encoder for one turn. Multi-turn position is
  tracked by counting wraps, so the wheel must not be spun faster than the
  configured I2C poll rate can follow.
- Settings survive normal reflashing because they live in NVS. Use
  `erase_flash` for a factory-fresh unit.

---

## License

See the repository's [`LICENSE`](../LICENSE) file.
