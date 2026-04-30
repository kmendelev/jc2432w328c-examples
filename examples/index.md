# Examples index

Progressive, self-contained working examples for the JC2432W328C
Cheap Yellow Display. Each example has its own `platformio.ini`,
`src/main.cpp`, `README.md` (teaching notes), and `CLAUDE.md`
(flash-and-run steps). They're ordered so earlier examples introduce
concepts that later ones build on, but every example stands alone —
you can jump straight to any of them.

Build and flash instructions common to all examples live in
[`CLAUDE.md`](./CLAUDE.md).

Difficulty tags: **F** foundational · **I** intermediate · **A** advanced.

| #  | Directory              | Level | What it teaches                                                                         | Extra setup          |
|----|------------------------|:-----:|------------------------------------------------------------------------------------------|----------------------|
| 01 | `01-display-basics`    |  F    | `tft.init`, rotation, colors, shapes, text. The post-init black-fill trick.             | none                 |
| 02 | `02-backlight-dim`     |  F    | PWM on GPIO 27 via the ESP32 `ledc` peripheral. Shows the backlight is just a GPIO.     | none                 |
| 03 | `03-touch-basics`      |  F    | CST816 driver in isolation; native vs. landscape coordinates; tracking-dot demo.        | none                 |
| 04 | `04-touch-paint`       |  I    | Fingerpaint: swatch bar, CLR button, drag-to-line with `drawWideLine`.                  | none                 |
| 05 | `05-ui-widgets`        |  I    | Reusable `Button` class with hit-testing and a small menu.                              | none                 |
| 06 | `06-wifi-connect`      |  I    | Associate to a network, show status + IP on screen.                                     | `secrets.h`          |
| 07 | `07-ntp-clock`         |  I    | Big-numeral clock with NTP time sync and a timezone offset.                             | `secrets.h`          |
| 08 | `08-http-text`         |  A    | Fetch a small JSON over HTTP, parse with ArduinoJson, render.                           | `secrets.h`          |
| 09 | `09-web-image`         |  A    | Fetch a JPEG over HTTPS, decode with JPEGDEC, render MCU-by-MCU. **The hard example.**  | `secrets.h`          |

## Setup expectations by tag

- **No extra setup** → flash and run.
- **`secrets.h`** → copy `secrets.h.example` to `secrets.h` inside the
  example directory and fill in your WiFi credentials (and any other
  values the example's README asks for). `secrets.h` is gitignored.

## Ideas for additions

Not implemented yet. PRs welcome.

- `10-sd-card` — read/write the onboard microSD slot (suspected
  but not confirmed; GPIO 19 reads as a pull-up at boot, which
  matches an empty slot).
- `11-ldr-sensor` — sample the suspected onboard photoresistor on
  GPIO 35.
- A capstone dashboard combining WiFi + NTP + HTTP + image render.
- OTA update flow.
