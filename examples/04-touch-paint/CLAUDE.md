# 04-touch-paint — flash and run

Display + CST816 capacitive touch. No WiFi, no extra setup.

## Build and flash

From inside this directory:

```bash
pio run -t upload -t monitor
```

See [`../CLAUDE.md`](../CLAUDE.md) for generic port-selection notes.

## What you should see

Serial:

```
=== 04-touch-paint ===
touch OK, chipID=0xB7
Ready. Tap a swatch; drag in the canvas to paint.
```

On the screen: color bar across the top (red highlighted), `CLR`
button on the right, black canvas below. Tap a swatch to select;
drag in the canvas to paint; tap `CLR` to wipe. Full description in
[`README.md`](./README.md).

## If something is wrong

- **Tapping a swatch selects a different one than the one you
  touched** — coordinate transform is off. Check `cst816.h`'s
  `toLandscape()` formula hasn't been changed, and see
  `03-touch-basics` for how to verify.
- **Strokes come out as disconnected dots instead of lines** —
  likely the poll interval is too long. It's 15 ms in `loop()`.
  Also check that `g_havePrev` isn't being reset between samples.
- **`CLR` button text wraps to a new line** — `setTextDatum(MC_DATUM)
  + drawString` is the fix; verify that logic in `drawBar()` wasn't
  replaced with `setCursor + print`.
