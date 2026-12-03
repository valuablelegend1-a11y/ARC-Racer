# ARC-Racer Wiring Guide

This guide covers the default build: **ESP32-WROOM-32**, **AS5600** magnetic
encoder, **four face buttons**, **two paddle shifters**, **one status LED**, and
an optional **16x2 LCD**. The LCD can show the live F1 25 lap dash when the
ESP32 is connected to Wi-Fi. Wi-Fi needs **no extra wiring**; the ESP32 antenna
is built in.

> **Before wiring:** disconnect power. Double-check polarity and never feed 5 V
> into an ESP32 GPIO. All ESP32 GPIOs are 3.3 V logic.

---

## 1. Power Overview

| Rail | Source | Used by |
| --- | --- | --- |
| 5 V | USB or external 5 V supply | ESP32 dev board `VIN`/`5V`, LCD `VDD`, LCD backlight |
| 3.3 V | ESP32 board regulator | AS5600, ESP32 I/O, optional I2C backpack |
| GND | Common ground | Everything |

- Tie **all grounds together**: ESP32, encoder, switches, LCD, and supply.
- Power the **AS5600 from 3.3 V only**. Do not use 5 V.
- A USB port is usually enough, but a powered hub or a stable **5 V / 1 A**
  supply is safer once the LCD backlight is added.
- Add a **100 uF** electrolytic capacitor across 5 V/GND near the board and a
  **100 nF** ceramic capacitor near the AS5600 if the wiring is long.
- Keep encoder and switch wiring away from motor power, injector drivers, and
  other noisy loads.

---

## 2. ESP32 Pin Assignments

These are the defaults from [`include/Config.h`](include/Config.h).

| GPIO | Function | Direction | Notes |
| --- | --- | --- | --- |
| 21 | I2C SDA | Bidirectional | AS5600 and optional I2C LCD |
| 22 | I2C SCL | Output | AS5600 and optional I2C LCD |
| 32 | Face button 1 | Input | Pull-up, active low |
| 33 | Face button 2 | Input | Pull-up, active low |
| 25 | Face button 3 | Input | Pull-up, active low |
| 26 | Face button 4 | Input | Pull-up, active low |
| 27 | Paddle up / right | Input | Pull-up, active low |
| 14 | Paddle down / left | Input | Pull-up, active low; outputs a PWM pulse at boot |
| 2 | Status LED | Output | Strapping pin; onboard LED on most boards |
| 4 | LCD RS | Output | Parallel LCD only |
| 16 | LCD EN | Output | Parallel LCD only |
| 17 | LCD D4 | Output | Parallel LCD only |
| 18 | LCD D5 | Output | Parallel LCD only |
| 19 | LCD D6 | Output | Parallel LCD only |
| 23 | LCD D7 | Output | Parallel LCD only |

Pins to leave alone on a WROOM-32:

- **GPIO6-GPIO11**: connected to the SPI flash. Never use them.
- **GPIO0, 2, 5, 12, 15**: boot strapping pins. GPIO2 is used only for the LED
  here, which is safe because the LED circuit pulls it low through a resistor.
- **GPIO34-GPIO39**: input-only; they cannot drive the LCD or LED.
- **GPIO16/GPIO17**: used by PSRAM on WROVER modules. This build targets
  WROOM-32, which has no PSRAM.

---

## 3. AS5600 Magnetic Encoder

### Connections

| AS5600 module pin | ESP32 pin | Notes |
| --- | --- | --- |
| VCC / 3V3 | 3.3 V | **Never 5 V** |
| GND | GND | Common ground |
| SDA | GPIO21 | I2C data |
| SCL | GPIO22 | I2C clock |
| DIR | GND or 3.3 V | Optional direction pin; firmware uses software invert |
| OUT | Not connected | Analog/PWM output not used |

The AS5600 has a fixed I2C address of **0x36**. Most breakout modules include
I2C pull-up resistors. If yours does not, add **4.7 kOhm** pull-ups from SDA
and SCL to **3.3 V**.

### Magnet mounting

- Use a **diametric** magnet (the type normally supplied with AS5600 modules).
- Centre it on the steering shaft axis.
- Keep the air gap around **0.5-3 mm**; check the `status` command or the LCD
  for `MAGNET: OK`.
- Mount the magnet on a non-ferrous hub. Steel brackets near the sensor can
  distort the field.
- The magnet must rotate with the wheel, and the sensor body must stay fixed to
  the wheel housing.

### Multi-turn steering

The AS5600 measures one 360-degree revolution. The firmware counts wraps to
track multi-turn steering. If the encoder is geared or belt-driven, set
`ENCODER_TURNS_PER_WHEEL_TURN` in `Config.h` and rebuild.

---

## 4. Buttons and Paddle Shifters

The firmware expects **active-low** inputs: each GPIO uses the ESP32 internal
pull-up and reads LOW when the switch closes to ground.

### 3-pin limit switch terminals

A typical 3-pin limit switch has:

| Terminal | Meaning |
| --- | --- |
| C / COM | Common contact |
| NO | Normally open: closed only while pressed |
| NC | Normally closed: open while pressed |

Use **COM + NO**:

```text
             ESP32 GPIO (internal pull-up)
                    |
                    |
                 [ NO ]
                    |
                 [ COM ]
                    |
                   GND
```

When the switch is pressed, NO connects to COM and pulls the GPIO to GND.

- Leave **NC unconnected** for this firmware.
- Do **not** connect COM to 3.3 V. It must go to GND.
- If you must use the NC contact, you would need to invert the input logic in
  the firmware; the default build does not do that.

### Switch table

| Physical input | GPIO | Default HID button | Suggested location |
| --- | --- | --- | --- |
| BTN1 | 32 | 1 | Face button 1 |
| BTN2 | 33 | 2 | Face button 2 |
| BTN3 | 25 | 3 | Face button 3 |
| BTN4 | 26 | 4 | Face button 4 |
| PADDLE_UP | 27 | 5 | Right / upshift paddle |
| PADDLE_DN | 14 | 6 | Left / downshift paddle |

Each switch needs only two wires (COM to GND, NO to GPIO). You can daisy-chain
the COM/GND wires between switches to reduce loom size.

For long cable runs, use shielded cable with the shield connected to GND at the
ESP32 end only, and keep the switch wires separate from motor or inverter
cabling.

---

## 5. Status LED

The default uses the **onboard LED on GPIO2** (active high).

For an external LED:

```text
GPIO2 ----[ 330 ohm ]----|>|---- GND
                         LED
```

- Anode (long leg) goes to the resistor/GPIO side; cathode (short leg) to GND.
- If your board's LED is active low, set `LED_ACTIVE_HIGH` to `0` in
  `Config.h`.
- Do not drive a high-power LED directly from a GPIO. Use a transistor for
  anything above a few milliamps.

---

## 6. Optional 16x2 LCD - Parallel (Default Build)

This is the **16-pin HD44780-compatible** module in **4-bit parallel mode**.
Only DB4-DB7 are used; DB0-DB3 stay unconnected.

> **Pin labels:** many modules print the data pins as **`D0`-`D7`** instead of
> **`DB0`-`DB7`**; they are the same pins. Some modules omit the **`RW`** label.
> If a `RW` pin **is** present, tie it to **GND** (write-only mode). If your
> module only exposes the labels `VSS, VDD, V0, RS, E, D0-D7, A, K` (no `RW`),
> wire it exactly as shown in the table below.

### 16-pin header

| LCD pin | Label on module | Connect to | Notes |
| --- | --- | --- | --- |
| 1 | VSS | GND | Ground |
| 2 | VDD | 5 V | Module logic supply |
| 3 | V0 | Contrast wiper | Potentiometer between 5 V and GND |
| 4 | RS | GPIO4 | Register select |
| 5 | RW | GND | Write-only mode (if the pin exists) |
| 6 | E | GPIO16 | Enable |
| 7 | D0 / DB0 | Not connected | Unused in 4-bit mode |
| 8 | D1 / DB1 | Not connected | Unused in 4-bit mode |
| 9 | D2 / DB2 | Not connected | Unused in 4-bit mode |
| 10 | D3 / DB3 | Not connected | Unused in 4-bit mode |
| 11 | D4 / DB4 | GPIO17 | Data bit 4 |
| 12 | D5 / DB5 | GPIO18 | Data bit 5 |
| 13 | D6 / DB6 | GPIO19 | Data bit 6 |
| 14 | D7 / DB7 | GPIO23 | Data bit 7 |
| 15 | A / LED+ | 5 V through 220 ohm | Backlight anode |
| 16 | K / LED- | GND | Backlight cathode |

Notes:

- Many modules already include a backlight resistor. Check the module; if it
  does, pin 15 can go directly to 5 V.
- Adjust the contrast pot until the text is readable. A blank screen is often
  just a contrast setting.
- The HD44780 is a 5 V part. Driving its inputs with 3.3 V GPIOs is common and
  usually works, but it is outside the datasheet's guaranteed input-high
  threshold. If your display is unreliable, power the LCD logic from 3.3 V
  (if the module allows it) or add a **74HC245 / 74HCT245** level shifter
  between the ESP32 and the LCD control/data pins.
- Never connect the LCD's 5 V rail to an ESP32 GPIO.

---

## 7. Optional 16x2 LCD - I2C Backpack

Build the `esp32dev_i2clcd` environment for a **PCF8574** backpack. It shares
the same I2C bus as the AS5600.

| Backpack pin | ESP32 pin | Notes |
| --- | --- | --- |
| VCC | 3.3 V or 5 V | See note below |
| GND | GND | Common ground |
| SDA | GPIO21 | Shared with AS5600 |
| SCL | GPIO22 | Shared with AS5600 |

- Default address is **0x27**. If your backpack uses **0x3F**, change
  `LCD_I2C_ADDRESS` in `Config.h` and rebuild.
- Powering the backpack from **3.3 V** keeps the I2C bus within ESP32 limits
  and is the safest choice. The backlight may be dimmer. If you power it from
  **5 V**, use a level shifter for SDA/SCL, or at minimum confirm that the
  backpack's pull-ups go to 3.3 V, not 5 V.
- Do not run the backpack's I2C pull-ups to 5 V while connected to the ESP32.
- Only one LCD type is active per build. The I2C build ignores the parallel
  LCD pins.

---

## 8. Wi-Fi (F1 Telemetry)

F1 25 telemetry is received over the ESP32's **built-in 2.4 GHz Wi-Fi**, so
there is **nothing extra to wire**. The antenna is on the ESP32 module itself.

- The ESP32-WROOM-32 uses its onboard PCB antenna. Do not cover it with metal,
  and avoid mounting the board inside a fully sealed metal enclosure if you
  need reliable Wi-Fi.
- **2.4 GHz only**: the ESP32 cannot join a 5 GHz SSID.
- On first boot, the wheel starts the open setup network **`ARC-Racer-Setup`**.
  Join it from a phone or laptop and browse to **`http://192.168.4.1/`** to pick
  your home network and enter the password.
- To re-open the portal later, **hold both paddles while powering on**, or send
  `wifi reset` in the serial console. No serial connection is needed for normal
  setup.
- In F1 25, open **Settings -> Telemetry Settings** and use the IP shown on the
  LCD, port **20777**, and UDP format **2025** or **2026 Season Pack**.
- The PC and ESP32 must be on the same LAN. Disable guest-network AP/client
  isolation and allow inbound UDP `20777` through the PC firewall.

---

## 9. Complete Connection Checklist

- [ ] AS5600 VCC to **3.3 V**, GND to GND, SDA to GPIO21, SCL to GPIO22.
- [ ] All six switches: **COM to GND**, **NO to the assigned GPIO**.
- [ ] Status LED (or onboard LED) on GPIO2 with the correct polarity.
- [ ] Parallel LCD: 5 V, GND, contrast pot, RS/EN/D4-D7 as listed; **D0-D3
      left unconnected**; **RW to GND if the pin exists**.
- [ ] I2C LCD: VCC, GND, SDA, SCL, address set correctly.
- [ ] Common ground between every module and the supply.
- [ ] No 5 V connection to any GPIO.
- [ ] Encoder magnet centred on the shaft with a 0.5-3 mm gap.
- [ ] Wi-Fi: 2.4 GHz network available; setup portal reachable at
      `http://192.168.4.1/` (no wiring required).
- [ ] Wiring secured and strain-relieved before power-up.

---

## 10. First Power-Up

1. Connect USB or the 5 V supply with the ESP32 unplugged from the wheel loom
   if possible, and check for shorts first.
2. Open the serial monitor at **115200 baud**.
3. Expect messages similar to:

   ```text
   ARC-Racer Wheel firmware v1.1.0
   BLE name: ARC-Racer Wheel
   Type 'help' for commands.
   Wi-Fi: credentials not configured
   Wi-Fi: setup AP "ARC-Racer-Setup" at http://192.168.4.1/
   Wi-Fi: connect to that network to choose your Wi-Fi and password
   F1 UDP: listening on port 20777
   AS5600 encoder: found
   Magnet: OK (status=0x20)
   Steering range: 900 deg, invert=0
   LCD: 16-pin parallel, 4-bit mode
   Pair with 'ARC-Racer Wheel' from your PC's Bluetooth settings.
   ```

4. The LCD shows `WIFI SETUP` / `192.168.4.1`. Join **`ARC-Racer-Setup`** and
   open **`http://192.168.4.1/`** to save your 2.4 GHz network. The serial log
   then prints `Wi-Fi: connected to ...` with the wheel's IP address, and the
   LCD changes to `F1 WAIT UDP`.
5. If the encoder is not found, recheck 3.3 V, GND, SDA/SCL, and pull-ups.
6. Calibrate with `center`, `range`, `invert`, and `save` as described in
   [`README.md`](README.md).

---

## 11. Safety and Reliability Notes

- **Disconnect power before changing wiring.**
- **Never apply 5 V to an ESP32 GPIO.** It can destroy the pin or the board.
- Use a common ground for the ESP32, encoder, LCD, and switches.
- Keep the AS5600 wires short and away from noisy motor cables.
- Do not power the wheel and high-current motors from the same small USB port
  without checking the current budget.
- Add strain relief so the encoder and switch wires cannot pull on solder
  joints.
- If the wheel is mounted in a metal housing, check that the housing does not
  short the LCD or ESP32 underside.
- Use heat-shrink or insulated connectors on the limit-switch terminals.
