# ARC-Racer Sim Wheel Firmware

Firmware for a DIY BLE sim-racing wheel built around an **ESP32-WROOM-32**,
an **AS5600 magnetic rotary encoder**, **four face buttons**, **two rear paddle
shifters**, an optional **16x2 character LCD**, and a single status LED.

The wheel presents itself to a PC as a Bluetooth LE HID gamepad. Steering is
sent on the normal **X axis** and on the HID **Steering** simulation control, so
it can be bound in games that expect either a wheel axis or a gamepad axis.

The same ESP32 also receives **F1 25 telemetry over Wi-Fi** and turns the 16x2
LCD into a single-screen lap dash: lap number, lap time, race position, gear,
speed, and RPM. The status LED blinks on every gear change.

> This firmware is **BLE + Wi-Fi only**. The ESP32-WROOM-32 has no native USB
> HID peripheral, so there is no USB cable mode. Pair over Bluetooth and
> provision Wi-Fi through the built-in captive portal, with no serial cable
> needed after flashing.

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
- **F1 25 telemetry over Wi-Fi**: receives UDP directly from the game (no PC
  bridge) and supports both the `2025` and `2026 Season Pack` packet formats.
- **Single-screen LCD dash**: current lap, lap time, race position, gear, speed,
  and RPM.
- **Wireless Wi-Fi setup**: open captive portal at `http://192.168.4.1/`, with
  credentials stored in NVS. No serial cable is required after flashing.
- **Gear-change LED blinker** on the status LED, in addition to the normal
  connected / advertising / fault patterns.
- **Status LED** with connected / advertising / fault patterns.
- **Settings stored in NVS** (centre, range, invert, dead zone, button map).
- **Serial console** for calibration, remapping, diagnostics, Wi-Fi control, and
  F1 telemetry diagnostics.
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

F1 telemetry also needs a **2.4 GHz Wi-Fi network** that both the ESP32 and the
gaming PC can reach. The ESP32 cannot use 5 GHz networks.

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
| `esp32dev` | 16-pin parallel LCD | Generic gamepad + steering | Default / recommended; BLE + F1 telemetry |
| `esp32dev_nolcd` | None | Generic gamepad + steering | No display |
| `esp32dev_i2clcd` | PCF8574 I2C backpack | Generic gamepad + steering | Fewer wires |
| `esp32dev_xinput` | 16-pin parallel LCD | Xbox / XInput | Games that only see Xbox controllers |
| `esp32dev_ble_only` | 16-pin parallel LCD | Generic gamepad + steering | BLE only; no Wi-Fi stack or F1 telemetry |

```bash
pio run -e esp32dev_nolcd
pio run -e esp32dev_nolcd -t upload
```

The four Wi-Fi-enabled environments (`esp32dev`, `esp32dev_nolcd`,
`esp32dev_i2clcd`, `esp32dev_xinput`) all include F1 telemetry. Use
`esp32dev_ble_only` if you only need the wheel and want the smallest image.

### Prebuilt binaries

Ready-to-flash binaries are in [`firmware/`](firmware/):

| File | Description |
| --- | --- |
| `arc-racer-generic-parallel-lcd.bin` | Application image, generic HID, parallel LCD, F1 telemetry |
| `arc-racer-generic-nolcd.bin` | Application image, generic HID, no LCD, F1 telemetry |
| `arc-racer-generic-i2c-lcd.bin` | Application image, generic HID, I2C LCD, F1 telemetry |
| `arc-racer-xinput-parallel-lcd.bin` | Application image, XInput, parallel LCD, F1 telemetry |
| `arc-racer-ble-only.bin` | Application image, generic HID, parallel LCD, BLE only |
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
2. On first boot the LCD shows `WIFI SETUP`. Join **`ARC-Racer-Setup`** and open
   **`http://192.168.4.1/`** to configure Wi-Fi (see
   [F1 25 Telemetry over Wi-Fi](#f1-25-telemetry-over-wi-fi)).
3. On the PC, open Bluetooth settings and add a device.
4. Select **`ARC-Racer Wheel`**.
5. The status LED turns solid when a host is connected.
6. Open the game's controller settings and bind steering to the **X axis** (or
   the **Steering** control, depending on the game).

Notes:

- Windows, macOS, and Linux all expose BLE gamepads, but some games only read
  XInput devices. If a game ignores the generic build, try the XInput build.
- Steam Input can help games that do not natively understand generic BLE
  gamepads.
- If the wheel stops appearing after a firmware change, run `forget` in the
  serial console (or remove the device in the OS) and pair again.

---

## F1 25 Telemetry over Wi-Fi

The ESP32 receives F1 25 telemetry **directly from the game over UDP**. No PC
bridge or extra software is needed, and no USB cable is used.

### 1. Connect the wheel to Wi-Fi

On first boot, the wheel creates an open setup network:

1. Power the wheel. The LCD shows `WIFI SETUP` and `192.168.4.1`.
2. On a phone or laptop, join the open Wi-Fi network **`ARC-Racer-Setup`**.
3. The setup page usually opens automatically. If not, browse to
   **`http://192.168.4.1/`**.
4. Pick your **2.4 GHz** network, enter the password, and press **Save and
   connect**. (5 GHz networks are not supported by the ESP32.)
5. The LCD shows `WIFI CONNECT`, then `F1 WAIT UDP` with the wheel's IP address.

The setup network is open only while the wheel is unconfigured or cannot reach
the saved network. It closes automatically after a successful connection.

To change Wi-Fi later:

- **Hold both paddle shifters while powering on** to force the setup portal, or
- send `wifi reset` in the serial console to erase the saved network, or
- send `wifi retry` to retry the saved network without erasing it.

Wi-Fi credentials are stored in the NVS namespace `arcwifi`; wheel settings use
`arcracer`. Normal reflashing does not erase them.

### 2. Point F1 25 at the wheel

In F1 25, open **Settings -> Telemetry Settings** and set:

| Setting | Value |
| --- | --- |
| UDP Telemetry | On |
| UDP IP Address | The IP shown on the LCD (for example `192.168.1.50`) |
| Port | `20777` (the firmware listens on this port) |
| UDP Send Rate | `20 Hz` recommended |
| UDP Format | `2025` or `2026 Season Pack` (both supported automatically) |

The PC and the ESP32 must be on the **same LAN**. Start a session and go on
track; the LCD switches from `F1 WAIT UDP` to the live dash.

### 3. Supported UDP formats

The parser detects the format from each packet header, so no rebuild is needed
when switching between the two F1 25 data formats.

| Format | Cars | LapData packet | CarTelemetry packet |
| --- | --- | --- | --- |
| `2025` | 22 | 1285 bytes | 1352 bytes |
| `2026 Season Pack` | 24 | 1399 bytes | 1448 bytes |

Unsupported formats and malformed packets are ignored. Telemetry is marked
stale after **3 seconds** without a valid packet, and the LCD returns to the
waiting screen.

### 4. Network notes

- The ESP32 is **2.4 GHz only**; it cannot join a 5 GHz SSID.
- Keep the PC and the ESP32 on the same subnet. Guest networks with **AP/client
  isolation** block UDP and will not work.
- Allow **inbound UDP port 20777** on the PC firewall.
- Wi-Fi and BLE share the 2.4 GHz radio. At high telemetry rates you may see
  slightly more HID latency; `20 Hz` telemetry is a good balance.
- Use `f1` in the serial console to see packet counts, detected format, player
  index, and the last packet size.

### 5. Console support (PS5 / Xbox)

The **telemetry and LCD dash work on consoles**, but the **wheel input does not**.

| Part | PS5 | Xbox | PC |
| --- | --- | --- | --- |
| F1 25 UDP telemetry to the ESP32 | ✅ | ✅ | ✅ |
| 16x2 LCD dash + gear-change LED | ✅ | ✅ | ✅ |
| ESP32 as the steering/button controller | ❌ | ❌ | ✅ |

- **Telemetry:** PS5 and Xbox versions of F1 25 expose the same UDP telemetry
  options. In the game set **UDP IP** to the ESP32's IP (shown on the LCD),
  **Port `20777`**, and format **`2025`** or **`2026 Season Pack`**. The console
  and the ESP32 must be on the same network.
- **Wheel input:** the ESP32 presents a **generic BLE HID gamepad**. PS5 and Xbox
  only accept their own controllers (DualSense / Xbox wireless) or officially
  licensed wheels, so the ESP32 is **not recognised as a controller** on a
  console.
- **To use the ESP32 wheel on PS5:** keep a DualSense (or a licensed wheel) as
  the actual controller and use the ESP32 only for the dash. The ESP32 wheel
  itself needs a **PC** for input.
- A PC in the middle (for example with a controller-remapping tool) can bridge a
  PS5 pad to the game, but it cannot make the ESP32 appear as a PS5 controller.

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
| `wifi [status\|retry\|reset]` | Wi-Fi link status, retry saved network, or erase credentials |
| `f1` or `telemetry` | F1 UDP diagnostics (port, packet counts, format, lap/car data) |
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

The F1 firmware shows **one fixed screen** (no page cycling) with live data:

```text
L3 1:23.456 P1
G4 287KMH 12150
```

- **Line 1:** current lap, current lap time, and race position (`P1`, `P2`, ...).
- **Line 2:** gear (`R`, `N`, `1`-`8`), speed in km/h, and engine RPM.
- The screen refreshes 10 times per second.
- A `-` is shown when the game has not supplied that value yet
  (`L-`, `P-`).

Waiting and fault screens:

| Screen | Meaning |
| --- | --- |
| `WIFI SETUP` / `192.168.4.1` | Setup portal is open; join `ARC-Racer-Setup` |
| `WIFI CONNECT` / `<ssid>` | Connecting to the saved network |
| `F1 WAIT UDP` / `<ip>` | Wi-Fi is up; waiting for F1 telemetry on port 20777 |
| `WIFI NO LINK` / `SETUP: BOOT+PAD` | Saved network failed; hold both paddles at power-on |
| `ENC:I2C ERROR` / `CHECK WIRING` | AS5600 is not responding |
| `ENC:NO MAGNET` / `CHECK MAGNET` | Magnet missing or out of range |

A splash screen is shown for the first 1.5 seconds after boot.

The `esp32dev_ble_only` build has no F1 dash and shows the classic BLE screen:
BLE state, configured range, live angle, and a `0/1` bar for the six physical
inputs.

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
| Short invert pulse (180 ms) | Gear change detected from F1 telemetry |
| Off | Boot / no power |

The **gear-change blinker** briefly inverts whatever the LED is doing each time
the telemetry gear value changes, so it works while the LED is solid (BLE
connected) or slowly blinking (advertising). Change `F1_SHIFT_BLINK_MS` in
`Config.h` to adjust the pulse length. It is inactive when telemetry is stale or
when the encoder has a fault.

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

**Wi-Fi setup page does not appear**
- Join the open **`ARC-Racer-Setup`** network first.
- If no captive prompt appears, browse to **`http://192.168.4.1/`** manually.
- Some phones show "no internet" and need you to keep the connection anyway.
- To re-open the portal later, hold **both paddles** while powering on, or send
  `wifi reset` in the serial console.

**Wi-Fi will not connect, or the portal keeps coming back**
- The ESP32 supports **2.4 GHz only**. A 5 GHz SSID will never connect.
- Re-check the password (it is case-sensitive) and signal strength.
- Send `wifi retry` after moving closer to the access point.
- Guest, hotel, and enterprise networks that require a browser login will not
  work. Use a normal home/router SSID instead.

**LCD shows `F1 WAIT UDP` while F1 25 is running**
- Confirm the IP on the LCD matches **Settings -> Telemetry Settings -> UDP IP**.
- Set the UDP port to **20777** and UDP format to **2025** or **2026**.
- Turn UDP telemetry on and make sure you are on track, not in a menu.
- Allow **inbound UDP 20777** through the PC firewall.
- Put the PC and ESP32 on the same LAN and disable AP/client isolation.
- Run `f1` in the serial console; `packets=0` means nothing is arriving.

**Telemetry drops out mid-session**
- The dash falls back to `F1 WAIT UDP` after **3 seconds** without data.
- Run `wifi` to check RSSI and `f1` to see the last packet age/size.
- Reduce the game's UDP send rate to **20 Hz** if the 2.4 GHz link is crowded.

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
  include/                Config.h and module headers (F1Telemetry, WifiSetup, ...)
  src/                    Firmware sources (BLE wheel, Wi-Fi portal, UDP parser, dash)
  firmware/               Prebuilt application and factory binaries
  README.md               This file
  WIRING.md               Detailed wiring and power notes
```

---

## Notes and Limits

- **BLE + Wi-Fi only**: no USB HID on the ESP32-WROOM-32.
- **PC input only**: generic BLE HID is not accepted by PS5 or Xbox as a
  controller. Console use is limited to the F1 telemetry dash; see
  [Console support](#5-console-support-ps5--xbox).
- **3.3 V logic**: never feed 5 V into a GPIO.
- The generic build exposes both an X axis and the HID steering control. Some
  games only read one of them; bind whichever appears in the game.
- The AS5600 is an absolute encoder for one turn. Multi-turn position is
  tracked by counting wraps, so the wheel must not be spun faster than the
  configured I2C poll rate can follow.
- F1 telemetry needs a **2.4 GHz** network on the same LAN as the game PC, with
  inbound **UDP 20777** allowed by the firewall.
- Wi-Fi and BLE share the 2.4 GHz radio; very high telemetry rates can add a
  little HID latency. `20 Hz` telemetry is recommended.
- Wi-Fi credentials live in NVS namespace `arcwifi`; wheel calibration and
  button mappings live in `arcracer`. Settings survive normal reflashing
  because they live in NVS. Use `erase_flash` for a factory-fresh unit and
  reconfigure Wi-Fi through the portal.
- The Wi-Fi-enabled builds use the `huge_app.csv` partition layout (3 MB
  application slot) and need a board with **4 MB** of flash.

---

## License

See the repository's [`LICENSE`](../LICENSE) file.
