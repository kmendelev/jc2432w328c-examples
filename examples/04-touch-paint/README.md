# 04 — Touch paint

## What this teaches

The first "real app" in this repo. Combines every previous example —
display setup, touch decoding, coordinate rotation — into a working
fingerpaint program: swatch bar, clear button, drag-to-line strokes.

Beyond the usability win of having something fun to play with, this
example teaches:

- **Event-driven UI on top of a polled touch driver.** How PRESS,
  CONTACT, and LIFT map onto "tap a button" vs. "draw a stroke".
- **The drag-to-line trick.** Instead of drawing a dot per sample,
  draw a wide line from the previous sample to the current one.
  Produces smooth strokes even when the touch panel samples at 60
  Hz and your finger moves quickly.
- **Simple hit-testing with slot arithmetic.** The color bar is
  eight equal slots; `slot = sx / SLOT_W` is all you need.

## How it works

### Layout

Landscape, 320×240, with a 30-pixel header bar:

```
+----------------------------------------------------+
| R | O | Y | G | C | B | M | CLR  |  <-- 30 px bar  |
+----+------------------------------+                |
|                                                    |
|                canvas (320 x 210)                  |
|                                                    |
+----------------------------------------------------+
```

Seven equal 40-pixel slots for the colors, plus a final 40-pixel
`CLR` slot that wipes the canvas.

### Event handling

```cpp
case CST816::PRESS:   handlePress(sx, sy);   break;
case CST816::CONTACT: handleContact(sx, sy); break;
case CST816::LIFT:    handleLift();          break;
```

- **PRESS.** The finger just touched down. If it's in the header
  bar, that's a button tap (select color or clear). If it's in the
  canvas, start a new stroke.
- **CONTACT.** The finger has moved while still down. Extend the
  current stroke to the new position.
- **LIFT.** The finger came off. End the stroke so the next PRESS
  starts a fresh one.

`g_havePrev` tracks whether there's a valid previous point to connect
a line to. It's cleared on LIFT and whenever the contact crosses
into the header — so releasing the finger or brushing across the
swatch bar both break the line cleanly.

### Drag-to-line

The touch panel samples at ~60 Hz, and a fast drag moves the finger
far between samples. Drawing only a circle per sample leaves visible
gaps. `tft.drawWideLine(x0, y0, x1, y1, width, c0, c1)` solves this
by connecting the previous sample to the current one with a filled
line of the desired thickness.

First touch (`g_havePrev == false`) still draws a circle — you need
*something* to appear even before you've moved.

### `CLR` label sizing

TFT_eSPI's size-2 GLCD font is 12 px per character. Three characters
plus 6 px of visual padding is 42 pixels, which doesn't fit in a
40 px slot. A naive `setCursor(x, y); print("CLR")` wraps the `R` to
the next line.

Fix: use datum-based drawing — `setTextDatum(MC_DATUM) +
drawString("CLR", center_x, center_y)` — combined with
`setTextWrap(false)` globally, so any future overflow clips instead
of wrapping. The `CLR` label is exactly centered in its slot and
stays there regardless of slot size.

This is a pattern that comes up constantly in tight UI layouts.

## Things to notice

- **`drawBar()` is only called on startup and on swatch change.**
  Repainting the bar once per frame would both be wasteful and cause
  visible flicker. It only changes when the highlighted swatch does.
- **`CANVAS_Y = BAR_H` means the canvas starts at y=30.** A touch at
  screen y=29 is in the bar; y=30 is in the canvas. No gap.
- **No undo, no save.** Intentional — those features add enough
  complexity to warrant their own example (maybe in Phase F).
- **The brush radius is fixed at 3.** Adjustable brush size is a
  good stretch — swap `g_brushRadius = 3` for a pair of + / -
  buttons in the header, or derive it from `s.gesture` (long press
  → thicker brush).
- **Drawing bleeds to the bezel.** The touch panel's usable area
  extends to the last ~10 px on each side, but the LCD keeps going.
  So you can draw into the bezel zone but you can't touch-paint
  there. That's a hardware fact, not a bug.

## Customization

Near the top of `src/main.cpp`:

- `BAR_H` — bar height. Increase for more comfortable buttons;
  decrease to give the canvas more room.
- `SWATCHES[]` — array of colors. Add or remove entries and
  `N_SLOTS`, `SLOT_W`, `CLR_X` recompute automatically. Seven
  colors give a tight 40 px per slot; with eight you'd need a
  bigger bar.
- `g_brushRadius` — brush thickness (in canvas pixels; `drawWideLine`
  draws a line of `2 × radius`).
- The "drag across the bar" behavior — currently breaks the stroke.
  Change `handleContact` to allow strokes that cross the bar if
  you want a painter that's less strict about boundaries.

No `secrets.h`; no network.

## Expected result

Serial:

```
=== 04-touch-paint ===
touch OK, chipID=0xB7
Ready. Tap a swatch; drag in the canvas to paint.
```

On the screen:

- The seven colored swatches across the top, with the leftmost
  (red) highlighted by a double white border (it's the initial
  selection).
- A dark grey `CLR` button in the last slot.
- A black canvas underneath.
- A small tip line at the bottom: "tap a swatch; drag to paint;
  tap CLR to wipe".

Tapping a swatch moves the white border to it. Dragging in the
canvas produces a smooth stroke of the selected color. Tapping
`CLR` wipes the canvas but leaves the bar untouched.
