# JC2432W328C — example sketches

[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](./LICENSE)
[![Platform](https://img.shields.io/badge/platform-PlatformIO-orange)](https://platformio.org/)
[![Framework](https://img.shields.io/badge/framework-Arduino-blue)](https://www.arduino.cc/)
[![MCU](https://img.shields.io/badge/MCU-ESP32-red)](https://www.espressif.com/en/products/socs/esp32)

Nine progressive, self-contained PlatformIO examples for the **Sunton
JC2432W328C** Cheap Yellow Display — a 2.8" capacitive-touch ESP32
dev board sold under a constellation of names: `JC2432W328C`,
`JC2432W328-C`, *"ESP32 2.8 inch Capacitive Display"*, *"Sunton CYD
Capacitive 2.8"*, ST7789 + CST816 combo on an ESP32 carrier.

Examples move from "draw a rectangle" to "fetch a JPEG over HTTPS,
decode it on a 4 MB ESP32, push it to the panel." Every fact in the
documentation was verified on real hardware. Every example was
flashed, run, and eyeballed before being checked in.

## Is this the right repo for your board?

This repo is for the **capacitive** variant — touch overlay is a
CST816 family chip on I²C. There's a near-identical *resistive*
variant (different model number, different touch chip — XPT2046 on
SPI) that this repo does **not** cover. The easiest way to tell:
the resistive version ships with a stylus; the capacitive version
doesn't. If you have an ESP32-S3 board, this also isn't the right
repo — the JC2432W328C uses a plain ESP32-D0WD-V3.

What you should see if you have the right one:

- 2.8" panel, 240 × 320, ST7789 driver.
- Capacitive touch (your finger works; a plastic stylus probably
  doesn't).
- USB-to-serial bridge identifies as a CH340 (`1a86:7523` on Linux).
- No PSRAM, 4 MB flash, single ESP32-D0WD-V3 SoC.

The board reference in [`CLAUDE.md`](./CLAUDE.md) has the full pinout
and quirks list.

## Quick start

```bash
git clone https://github.com/kmendelev/jc2432w328c-examples.git
cd jc2432w328c-examples/examples/01-display-basics
pio run -t upload -t monitor
```

The first build downloads the ESP32 toolchain and TFT_eSPI (~100 MB,
one-time). Subsequent rebuilds take seconds. If you've never used
PlatformIO before, [`examples/CLAUDE.md`](./examples/CLAUDE.md) walks
through every step including the CH340 driver question.

## What you'll need

- A JC2432W328C board (capacitive variant, see above).
- A data-capable USB cable (a surprising number of charging cables
  look identical).
- [PlatformIO](https://platformio.org/) — CLI or the VSCode extension.
- A CH340 USB-to-serial driver — built into Linux, install from
  [WCH](https://www.wch-ic.com/downloads/CH341SER_ZIP.html) on macOS
  or Windows.

For the WiFi-using examples (`06`–`09`) you'll also fill in a
`secrets.h` per-example with your network credentials. Each example
ships a `secrets.h.example` template you copy and edit; the real
file is gitignored.

## The progression

| #  | Example                                                    | Difficulty   | What you'll learn                                                          |
|----|------------------------------------------------------------|:------------:|----------------------------------------------------------------------------|
| 01 | [`01-display-basics`](./examples/01-display-basics/)       | Foundational | `tft.init`, rotation, colors, shapes, text. The post-init black-fill trick. |
| 02 | [`02-backlight-dim`](./examples/02-backlight-dim/)         | Foundational | PWM via the ESP32 `ledc` peripheral.                                       |
| 03 | [`03-touch-basics`](./examples/03-touch-basics/)           | Foundational | CST816 driver, native ↔ landscape coordinates, tracking-dot demo.          |
| 04 | [`04-touch-paint`](./examples/04-touch-paint/)             | Intermediate | Fingerpaint: swatch bar, CLR button, drag-to-line.                         |
| 05 | [`05-ui-widgets`](./examples/05-ui-widgets/)               | Intermediate | Reusable `Button` class, hit-testing, debounced taps.                      |
| 06 | [`06-wifi-connect`](./examples/06-wifi-connect/)           | Intermediate | Associate to WiFi, show status + IP on screen.                             |
| 07 | [`07-ntp-clock`](./examples/07-ntp-clock/)                 | Intermediate | NTP sync + POSIX timezone + big-numeral clock.                             |
| 08 | [`08-http-text`](./examples/08-http-text/)                 | Advanced     | HTTPS GET + ArduinoJson + small dashboard.                                 |
| 09 | [`09-web-image`](./examples/09-web-image/)                 | Advanced     | HTTPS fetch + JPEG decode + render MCU-by-MCU.                             |

[`examples/index.md`](./examples/index.md) has more detail.

## How the docs are organized

Each example directory has the same four files:

- `platformio.ini` — board, framework, build flags, library deps.
- `src/main.cpp` — single-file sketch. Comments explain *why*
  non-obvious choices were made; well-named code explains the *what*.
- `README.md` — teaching notes. The "why" of the example, things to
  notice, customization hints, expected result, troubleshooting.
- `CLAUDE.md` — operational notes. Flash steps, expected output,
  what to do when something fails. Useful for Claude Code (and other
  AI agents) but works fine as a quick reference for humans too.

The split is deliberate: `README.md` is for someone learning,
`CLAUDE.md` is for someone running. There's no shared library
directory — each example carries its own copy of any helper code so
you can grab one folder and build it in isolation.

## Verified hardware facts

The board reference ([`CLAUDE.md`](./CLAUDE.md)) is the result of
register-level probing, not vendor datasheet copy-paste. Highlights:

- Display is **ST7789V3** with `TFT_INVERSION_OFF` and `TFT_BGR`
  byte order. Not ILI9341.
- Display is on **HSPI** (`USE_HSPI_PORT=1`), not VSPI.
- Backlight (GPIO 27) is a plain GPIO — no magic, drives HIGH for on.
- Touch is **CST816T** (chip ID `0xB7` at register `0xA7`), I²C
  address `0x15`. Same protocol as CST816S.
- Touch coordinates arrive in the **native panel frame** (240 × 320
  portrait); landscape needs `sx = ny; sy = 239 - nx`.
- **No PSRAM.** ~180 KB free heap after WiFi is up.
- MISO is **not wired** to the display — `tft.readcommand*` returns
  garbage. Visual testing only.

## Contributing

Bug fixes, clarifications, and new examples (`10-sd-card` and
`11-ldr-sensor` are high on the wish list) are welcome. Open an
issue first if you're planning a substantial change so we don't
duplicate work.

## License

MIT. See [`LICENSE`](./LICENSE).
