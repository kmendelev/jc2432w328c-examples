# 03-touch-basics — flash and run

Display + CST816 capacitive touch. No WiFi, no extra setup.

## Build and flash

From inside this directory:

```bash
pio run -t upload -t monitor
```

See [`../CLAUDE.md`](../CLAUDE.md) if you need to override the serial
port.

## What you should see

Serial:

```
=== 03-touch-basics ===
touch OK, chipID=0xB7 (expect 0xB7 on CST816T)
```

Then one line per press/lift as you touch. See
[`README.md`](./README.md) for the full breakdown.

## If something is wrong

- **"touch init FAILED" on serial and screen** — the I²C scan didn't
  find anything at `0x15`. Double-check that `SDA=33, SCL=32` and the
  reset on `GPIO 25` is being driven. A common gotcha is another
  `Wire.begin()` earlier in your program pinning the bus to wrong
  pins.
- **`chipID` is `0xB4`, `0xB5`, or `0xB6`** — you have a different
  chip in the CST816 family. Protocol is identical; no code change
  needed. The banner message is just informational.
- **Cursor appears mirrored** — the `toLandscape` transform assumed
  USB-port-on-the-left. Flip `sx` or `sy` (by changing the sign in
  `cst816.h`) until corner taps match corners.
- **No events at all even though init succeeds** — try lengthening
  the RST LOW pulse to 50 ms; some boards are slow to come up.
