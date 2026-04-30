# 01-display-basics — flash and run

Pure display example. No WiFi, no touch, no extra setup.

## Build and flash

From inside this directory:

```bash
pio run -t upload -t monitor
```

If your board shows up on a port other than `/dev/ttyUSB0`, override
at the command line (see [`../CLAUDE.md`](../CLAUDE.md) for how to
find the right port):

```bash
pio run -t upload --upload-port <your-port>
pio device monitor --port <your-port>
```

## What you should see

Serial console:

```
=== 01-display-basics ===
```

Screen cycles through: a brief garbage pattern, black, four rotation
screens, a color/gradient screen, a shapes screen, a text screen,
then a "ready" banner, then loops. Full description and expected
timing in [`README.md`](./README.md).

## If something is wrong

- **Screen stays black** — check `TFT_BL=27` is in `platformio.ini`
  and the backlight `digitalWrite(27, HIGH)` line is intact in
  `setup()`.
- **Reds and blues swapped** — `TFT_RGB_ORDER=TFT_BGR` missing from
  build flags.
- **Screen looks scrambled or upside-down** — check
  `TFT_WIDTH=240` / `TFT_HEIGHT=320` and that `setRotation(1)` is
  called after `init()`.
- **Compile errors about `TFT_eSPI.h`** — run `pio lib update` or
  delete `.pio/` and rebuild; first run downloads the library.
