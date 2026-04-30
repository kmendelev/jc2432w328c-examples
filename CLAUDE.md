# JC2432W328C — Board Reference

A high-confidence reference for the **Sunton JC2432W328C** Cheap Yellow
Display (CYD): a 2.8" ESP32 dev board with a capacitive touchscreen,
sold on Amazon under names like *"2.8 inch ESP32 Display JC2432W328C
Capacitive Touchscreen 240×320 TFT LCD Module ESP-32 Development Board
ST7789"*. The PCB silkscreen sometimes drops the trailing `C`, but the
capacitive and resistive variants are different boards; this document
covers only the capacitive one.

Every fact below was verified on a real unit via register-level
probes. Items we haven't verified are called out explicitly.

## What's in the box

- The board itself: 2.8" TFT panel (ST7789V3) with a CST816T capacitive
  touch overlay, soldered to an ESP32-based carrier PCB.
- A USB-C or micro-USB cable (varies by batch).
- **No stylus.** The absence of a stylus is the easiest way to confirm
  you have the capacitive variant — the resistive variant ships with
  one.

## Confirmed hardware facts

### MCU and memory

| Field | Value |
|---|---|
| Chip | ESP32-D0WD-V3 (rev 3.1) |
| Cores / clock | 2 × 240 MHz |
| Crystal | 40 MHz |
| Radios | WiFi + BT + BLE |
| Flash | 4 MB, DIO, 40 MHz |
| PSRAM | **none** |
| Free heap after boot | ~350 KB |
| USB bridge | CH340 (`1a86:7523`) |

Default partition layout (4 MB OTA): `nvs` 20 KB, `otadata` 8 KB,
`app0`/`app1` 1.25 MB each, `spiffs` 1.375 MB, `coredump` 64 KB.

### Display — ST7789V3 on HSPI

| Pin | Signal |
|---|---|
| GPIO 13 | MOSI |
| GPIO 12 | MISO (not wired to display; see quirks) |
| GPIO 14 | SCLK |
| GPIO 15 | CS |
| GPIO  2 | DC |
| —       | RST (not wired; pass `-1`) |
| GPIO 27 | Backlight (active **HIGH**) |

Required TFT_eSPI build flags:

```
-D ST7789_DRIVER=1
-D TFT_RGB_ORDER=TFT_BGR
-D TFT_INVERSION_OFF=1
-D USE_HSPI_PORT=1
-D TFT_WIDTH=240
-D TFT_HEIGHT=320
```

Using `ILI9341_DRIVER` gives a permanently black screen. Leaving
`TFT_RGB_ORDER` at default produces swapped red/blue.

Landscape orientation: `tft.setRotation(1)` → **320 × 240**, USB port
on the left.

Working integrations: see [`examples/01-display-basics/`](./examples/01-display-basics/)
for shapes/text/colors and [`examples/02-backlight-dim/`](./examples/02-backlight-dim/)
for `ledc` PWM on the backlight pin.

### Touch — CST816T capacitive controller on I²C

| Pin | Signal |
|---|---|
| GPIO 33 | SDA |
| GPIO 32 | SCL |
| GPIO 25 | RST (active LOW pulse, then HIGH) |
| GPIO 36 | IRQ (active LOW, input-only pin) |
| —       | I²C address `0x15` |

Reset sequence: drive `RST` LOW ≥10 ms, HIGH, wait ≥100 ms, then scan.

Chip ID (register `0xA7`) returns **`0xB7`** — that's a CST816**T**,
a sibling of the more commonly referenced CST816S. The register
layout and event protocol are identical across the CST816 family.

Configuration writes that keep the chip awake and responsive:

| Register | Value | Meaning |
|---|---|---|
| `0xFE` | `0x01` | `DisAutoSleep` — don't fall asleep between polls |
| `0xEC` | `0x01` | `MotionMask` — enable motion events |
| `0xFA` | `0x70` | `IrqCtl` — enable all IRQ sources |

**Touch data registers** (poll by reading 7 bytes starting at `0x00`):

| Reg | Name | Notes |
|---|---|---|
| `0x01` | `GestureID` | 0 none · 1–4 swipe U/D/L/R · 5 click · 0x0B dbl · 0x0C long |
| `0x02` | `FingerNum` | 0 or 1 |
| `0x03` | `XH` | bits 7:6 = event (`00` press, `10` contact, `01` lift); bits 3:0 = x high nibble |
| `0x04` | `XL` | x low byte |
| `0x05` | `YH` | bits 3:0 = y high nibble |
| `0x06` | `YL` | y low byte |

Coordinates arrive in the **native panel frame (240 × 320 portrait)**.
For landscape drawing apply:

```
sx = ny;            // screen x = native y
sy = 239 - nx;      // screen y = 239 - native x
```

Verified with corner taps. A ~10 px bezel dead-zone on each edge is
physical — don't design UI flush to the edges.

Event FSM: `press` (finger touchdown) → `contact` (repeats while
held) → `lift` (release).

Working integrations: [`examples/03-touch-basics/`](./examples/03-touch-basics/)
contains a complete CST816 driver header (`cst816.h`) reused
verbatim by `04-touch-paint` and `05-ui-widgets`. The press-debounce
quirk is documented in `05`'s `handlePress()` — the CST816
occasionally re-asserts PRESS during a single contact, so discrete
tap handlers need an "already holding" guard.

## Unconfirmed / suspected

- **SD card slot.** GPIO 19 reads a pull-up at boot, which matches an
  empty microSD slot. Never probed a card.
- **LDR (photoresistor).** GPIO 35 reads low at boot in a dim room,
  hinting at an LDR divider, but we haven't done an ADC sweep to
  confirm.
- **Onboard status LED.** No definitive pin identified.

Each of these is a potential stretch example.

## Known quirks

- **MISO is not wired to the display.** `tft.readcommand*` calls
  return floating-bus values (`40 40 40`, `00 00 00`, `42 42 42 42`).
  You **cannot** verify the panel controller via ID registers — visual
  testing is the only ground truth. Common limitation on cheap CYDs.
- **Post-init RAM garbage on panel.** Between `tft.init()` and your
  first fill, the panel briefly displays uninitialized GRAM contents
  (seen as a half-solid + half-checkerboard pattern). Mitigation: call
  `tft.fillScreen(TFT_BLACK)` immediately after `tft.init()`.
- **Font-width math in tight slots.** TFT_eSPI's size-2 GLCD font is
  12 px/char, not 10. Three characters in a 40 px slot with padding
  overflows. Use `setTextDatum(MC_DATUM) + drawString` instead of
  cursor + `print` whenever a label must fit a constrained box.
  Pair with `setTextPadding()` to erase the previous string atomically
  and avoid flicker — see `examples/02-backlight-dim/` and
  `examples/07-ntp-clock/` for the pattern.
- **Backlight is a regular GPIO.** No magic — GPIO 27 high = on, low
  = off. You can PWM it with the ESP32 `ledc` peripheral; see
  `examples/02-backlight-dim/`.
- **GPIO pull-direction probe cannot distinguish the touch type.**
  XPT2046 resistive and CST816 capacitive present identical pull
  patterns at boot. To identify touch, do an I²C scan on
  `Wire.begin(33, 32)` — any ack ⇒ capacitive.

## Coordinate system summary

| Frame | Size | Used by |
|---|---|---|
| Native display | 240 × 320 portrait | TFT_eSPI internals |
| Landscape screen | 320 × 240 | Your drawing calls at `setRotation(1)` |
| Native touch | 240 × 320 portrait | CST816 register reads |
| Landscape touch | 320 × 240 | Apply the rotation formula above |

## Build and flash

See [`examples/CLAUDE.md`](./examples/CLAUDE.md) for the generic
PlatformIO workflow. Every example in `examples/` follows the same
pattern: `pio run -t upload && pio device monitor`.

## Pointers

- [`examples/`](./examples/) — progressive, standalone working
  examples.
- [`README.md`](./README.md) — overview and quick start.
