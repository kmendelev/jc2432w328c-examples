# 02-backlight-dim — flash and run

Display + PWM on GPIO 27. No WiFi, no touch, no extra setup.

## Build and flash

From inside this directory:

```bash
pio run -t upload -t monitor
```

See [`../CLAUDE.md`](../CLAUDE.md) if the port auto-detect picks the
wrong device.

## What you should see

Serial:

```
=== 02-backlight-dim ===
ledc on GPIO 27, channel 0, freq 5000 Hz, 8-bit duty
sweeping backlight...
```

On the screen, an info panel plus a numeric readout and progress bar,
with the whole display smoothly dimming from full brightness to black
and back, on a ~4-second cycle. Full description in
[`README.md`](./README.md).

## If something is wrong

- **Screen is dark and stays dark** — the `ledc` setup may have
  failed to attach. Check that `BL_PIN = 27` and that you didn't add
  `-D TFT_BL=27` back into `platformio.ini` (it would fight with
  `ledc`).
- **Visible flicker** — `BL_FREQ_HZ` is too low. Bump it to 5000 or
  higher.
- **Brightness jumps instead of fading** — `STEP_DELAY_MS` is too
  large or the loop is blocked by something else. The example uses 8
  ms per step by default.
