# Building and flashing the examples

Every example in this directory is a self-contained PlatformIO project.
If you can run `pio run -t upload` in one of them, you can run all of
them — the commands are identical.

## Prerequisites

1. **A JC2432W328C board** (the capacitive CYD this repo is about; see
   [`../CLAUDE.md`](../CLAUDE.md) for hardware details).
2. **A USB cable** that carries data, not just power. A surprising
   number of charging-only cables look identical.
3. **PlatformIO.** Either:
   - The VSCode extension — installs its own toolchain.
   - The CLI — `pip install platformio` or use your distro's package.
4. **A CH340 driver.** The JC2432W328C uses a CH340 USB-to-serial
   bridge (`1a86:7523`). Linux has it built in. macOS and Windows
   usually need a driver install from WCH's website — your OS will
   hand you a cryptic serial-port error if it's missing.

## The three commands you need

From inside any example directory:

```bash
pio run                  # build
pio run -t upload        # build + flash
pio device monitor       # open a serial console
```

You can combine them:

```bash
pio run -t upload -t monitor
```

## Finding your serial port

The example's `platformio.ini` hard-codes a port that works on a Linux
dev machine:

```
upload_port  = /dev/ttyUSB0
monitor_port = /dev/ttyUSB0
```

On macOS and Windows it's different. List what's connected:

```bash
pio device list
```

Find the entry whose description mentions **CH340** or **USB-SERIAL
CH340**, note the port name, and either edit `platformio.ini` or
override at the command line:

```bash
pio run -t upload --upload-port /dev/tty.wchusbserial1420
pio device monitor --port /dev/tty.wchusbserial1420
```

Typical values by OS:

| OS | Port pattern |
|---|---|
| Linux | `/dev/ttyUSB0` (first), `/dev/ttyUSB1`, ... |
| macOS | `/dev/tty.wchusbserial*` or `/dev/cu.wchusbserial*` |
| Windows | `COM3`, `COM4`, ... (check Device Manager) |

If PlatformIO still can't find the board after `pio device list` shows
it: on Linux, check that your user is in the `dialout` group
(`sudo usermod -aG dialout $USER`, then log out and back in). On
macOS, first-time CH340 installs sometimes need a reboot.

## Serial settings

All examples log at **115200 baud**. That's already set in
`platformio.ini`; `pio device monitor` picks it up automatically.

## First flash, from scratch

```bash
cd examples/01-display-basics
pio run -t upload
pio device monitor
```

The first build downloads the ESP32 toolchain and libraries (~100 MB,
one-time). Subsequent builds take seconds.

## When to reset the board manually

The CH340 bridge on this board drives the ESP32's `EN` and `IO0` pins
via DTR/RTS, so `pio run -t upload` handles reset automatically. You
generally don't need to press anything.

There's one exception: if you want to capture the boot banner after
flashing, opening `pio device monitor` late means you miss it. Either:

- Pass `-t upload -t monitor` so monitor opens as soon as upload
  finishes, or
- Press the `EN` (reset) button on the board **after** the monitor is
  already listening.

## Code conventions across examples

So you know what to expect when you open any `src/main.cpp`:

- **Pin constants** are declared at the top of the file with
  `constexpr`, grouped with a short comment.
- **Reusable classes** (like the CST816 touch driver) are copied
  verbatim between examples that need them. Each example stays
  self-contained; there is no shared library directory.
- **Comments** explain *why* a non-obvious choice was made, not *what*
  the code does.
- **Colors** use named TFT_eSPI macros (`TFT_RED` etc.), except in
  example 01 where we're explicitly teaching how 16-bit RGB565 encoding
  works.
- **Secrets** (WiFi SSID/password, API keys) live in a `secrets.h`
  that is gitignored. Each example that needs them ships a
  `secrets.h.example` you should copy and fill in — see the individual
  example's `CLAUDE.md` and `README.md`.

## Troubleshooting quick reference

| Symptom | Usual cause |
|---|---|
| `Failed to connect to ESP32: Timed out waiting for packet header` | Wrong port, charging-only cable, or missing CH340 driver. |
| Screen stays black | BL (backlight, GPIO 27) not driven HIGH. Happens if you changed build flags. |
| Colors are swapped red/blue | `TFT_RGB_ORDER=TFT_BGR` missing from build flags. |
| Screen shows a half-solid, half-checkerboard pattern briefly | Expected. Mitigated by `tft.fillScreen(TFT_BLACK)` right after `tft.init()`. |
| Touch doesn't respond | Check the CST816 reset pulse (GPIO 25) and that you're writing `0x01` to register `0xFE` to disable auto-sleep. |
| Permission denied on `/dev/ttyUSB0` | Linux: add your user to the `dialout` group. |

More detail for specific examples lives in each example's own
`README.md` and `CLAUDE.md`.
