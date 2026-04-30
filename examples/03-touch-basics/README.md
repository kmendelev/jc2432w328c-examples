# 03 — Touch basics

## What this teaches

Everything you need to use the CST816T capacitive touch controller on
the JC2432W328C: the reset sequence, the I²C register layout, the
press/contact/lift event protocol, and — most importantly — the
coordinate transform from the chip's native portrait frame (240×320)
to your landscape drawing frame (320×240).

Flash this and you get a yellow dot that follows your finger, plus a
live readout showing both native and screen coordinates. If this
works, every subsequent example's touch handling will too.

## How it works

### The `CST816` class

`src/cst816.h` is a drop-in header — copy it verbatim into any
future example that needs touch. It handles:

- **Reset.** Pulses `GPIO 25` LOW then HIGH with the required timing.
- **I²C bring-up.** `Wire.begin(33, 32, 400000)` at the fast-mode
  rate the chip supports.
- **Chip-ID check.** Reads register `0xA7`; expects `0xB7` on a
  CST816T (other CST816 family chips return `0xB4..0xB6`).
- **Awake config.** Writes three registers (`0xFE`, `0xEC`, `0xFA`)
  to stop auto-sleep, enable motion tracking, and turn on all IRQ
  sources.
- **Polling.** `poll()` reads seven bytes starting at register `0x00`
  and decodes them into a `Sample { valid, event, x, y, gesture }`.
- **Rotation helper.** `toLandscape(nx, ny, sx, sy)` is the static
  function every example calls after `poll()`.

That header is deliberately copy-pasted — not shared via
`lib_extra_dirs` — so each example stays independently readable. The
duplication is the price we pay for that readability; it's about
130 lines per copy.

### The coordinate transform

The chip reports:

```
nx ∈ [0..239]   // panel's physical long axis, swapped into "x"
ny ∈ [0..319]   // panel's physical short axis, swapped into "y"
```

For landscape with `tft.setRotation(1)` (USB port on the left):

```
sx = ny          // what the chip calls y is your screen's x
sy = 239 - nx    // flip and swap the short axis
```

If painting ends up mirrored on your board (different panel
orientation relative to the USB port), flip the sign on whichever
line needs it.

### The render loop

`loop()` polls every 15 ms. On each valid sample it updates the
header text and draws the cursor at the new position — erasing the
previous dot first so you see a single clean cursor, not a trail.
When `poll()` reports no finger for a frame, a synthetic `LIFT` is
printed once, the dot is erased, and the header resets.

### Flicker-free header

The header row reuses the same `setTextPadding` + only-on-change
pattern you saw in `02-backlight-dim`: the readout is redrawn every
poll but `drawString` fills its own background in one shot, so there's
no visible blank frame.

## Things to notice

- **Polling rate is 15 ms, not zero.** You could poll faster, but
  the chip itself samples at its internal rate — reading more often
  just burns I²C bandwidth without extra data. At 15 ms you catch
  every event the chip publishes.
- **`Wire.end()` in `begin()`** — defensive clean-up in case you
  call `begin()` twice. Harmless on a fresh boot, essential if a
  previous sketch configured `Wire` for different pins.
- **Chip ID varies within the family.** `0xB7` is CST816T (what
  this board ships with). If you get `0xB5` or `0xB6` the same code
  works — the protocol is identical across the family.
- **`inCanvas()` prevents the cursor from painting over the
  header.** If you remove the check and swipe into the top ~22
  pixels, you'll see the yellow dot overwrite the readout. Useful
  fact when designing UI: the touch panel has no physical separator;
  it's all on you to respect layout boundaries.
- **Bezel dead-zone.** You can't physically tap the last ~10 px on
  any edge because the plastic bezel covers them. Don't put
  interactive elements there.

## Customization

Near the top of `src/main.cpp`:

- `HEADER_H` — height of the readout row. Bumping it moves the
  canvas down.
- `CURSOR_R` — radius of the tracking dot. Try 2 for a precision
  cursor, 20 for a "fat finger" visualization.
- Colors for the cursor (`TFT_YELLOW` fill, `TFT_WHITE` outline)
  and header (`TFT_NAVY` bg, `TFT_WHITE` text).
- Polling interval in `loop()` — the `< 15` check. Lower values
  burn more CPU on I²C but don't produce more data.

In `src/cst816.h` the pin constants at the top of the class are
specific to the JC2432W328C. For a different board with the same
chip, only those four numbers change.

No `secrets.h`; no network.

## Expected result

Serial:

```
=== 03-touch-basics ===
touch OK, chipID=0xB7 (expect 0xB7 on CST816T)
PRESS   native=(...) screen=(...) gest=0x...
LIFT    native=(...) screen=(...) gest=0x...
```

On the screen:

- Navy header row across the top with live coordinates.
- Grey instructions in the middle of the canvas until you touch.
- A yellow cursor dot that follows your finger with a thin white
  outline. Lift your finger and the dot disappears.
- Header updates in real time; no flicker.

If `chipID` is anything other than `0xB7`, it's still probably a
CST816-family chip (the `0xB4..0xB7` range); the sketch should still
work, but the banner will look different.
