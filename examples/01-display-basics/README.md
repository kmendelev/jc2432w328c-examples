# 01 — Display basics

## What this teaches

A guided tour of everything you need to put pixels on the JC2432W328C's
ST7789 screen with TFT_eSPI: initializing the driver, choosing a
rotation, picking colors (both named and manually-encoded RGB565),
drawing primitives, and placing text with different sizes and anchor
points. It also shows — deliberately — the "garbage pattern" the panel
holds between power-on and your first `fillScreen`, and how to make it
go away.

If you can flash this and see all four phases cycle on your screen,
every subsequent example's display setup is guaranteed to work too.

## How it works

The sketch is built around five phases that run in sequence:

1. **Phase 0 — "black fill" trick.** Runs once at setup. After
   `tft.init()` the panel holds whatever was in its GRAM — a
   half-solid, half-checkerboard mess on a fresh boot. The sketch
   waits 1.5 seconds so you can see it, then calls
   `tft.fillScreen(TFT_BLACK)`. In production code you'd do the fill
   *immediately* after `init()`; we only delay it here for the lesson.

2. **Phase 1 — rotations.** Cycles through `setRotation(0..3)`. Each
   rotation repaints the screen a different color, prints its name,
   and draws a small up-arrow so you can see where "up" is for each
   orientation. Landscape (`setRotation(1)`) is what almost every
   real example in this repo uses — USB port on the left, 320×240.

3. **Phase 2 — colors and RGB565.** Three rows:
   - Named color macros (`TFT_RED`, `TFT_CYAN`, ...).
   - A horizontal gradient painted one column at a time, computed
     with a `constexpr rgb565(r,g,b)` helper that shows how 24-bit
     RGB collapses to 16 bits: 5 red, 6 green, 5 blue.
   - An 8-step grayscale ramp so you can see how much resolution
     `(v,v,v)` actually has.

4. **Phase 3 — shapes.** Side-by-side outlined vs. filled versions
   of the four primitives you'll reach for most: line, rectangle,
   circle, triangle.

5. **Phase 4 — text.** Two independent demos on one screen:
   - Four `setTextSize()` values of the built-in GLCD font, so you
     can eyeball glyph dimensions at each scale.
   - Three `setTextDatum()` anchors (`TL`, `MC`, `BR`) painted with
     the same string but different reference points, with a red
     dot marking where each anchor actually sits.

After phase 4 the screen goes to a brief "ready" state and loops back
to phase 1, so you can rewatch the tour without resetting the board.

## Things to notice

- **The post-init pattern is real and unavoidable.** The panel's
  display RAM isn't cleared by reset, so it shows stale bytes from
  whatever the previous sketch wrote. Your code doesn't *cause* it;
  your code just has the opportunity to cover it up on the first
  `fillScreen`. Every example in this repo does the fill immediately
  after `init()`; this example is the one exception, for
  educational effect.

- **Rotation is baked into what `tft.width()` / `tft.height()`
  return.** At `setRotation(0)` or `(2)` (portrait), `width() == 240`
  and `height() == 320`. At `setRotation(1)` or `(3)` (landscape),
  they flip. The phase-1 loop relies on this so it doesn't have to
  special-case each rotation.

- **`TFT_BGR` is mandatory for this panel.** Omit
  `-D TFT_RGB_ORDER=TFT_BGR` in `platformio.ini` and phase 2's "RED"
  swatch will be blue. That's the first thing to check if colors look
  wrong on a variant board.

- **`MC_DATUM` is your friend for fitting text into tight boxes.**
  Phase 4's datum demo previews a technique the paint example (04)
  relies on heavily to center "CLR" in a 40-pixel slot.

- **Fonts cost flash.** `platformio.ini` loads only `GLCD`, `Font2`,
  and `Font4`. Adding more (`LOAD_FONT6..8`) is a couple of KB each;
  leaving them out keeps the binary small.

## Customization

Everything you might want to tune is near the top of `src/main.cpp`:

- **Phase dwell times** — the `delay(...)` calls at the end of each
  phase. Shorten for faster cycling, lengthen if you want to study
  the screen longer.
- **Backlight** — `digitalWrite(27, HIGH)` in `setup()` turns it on
  unconditionally. Setting it `LOW` turns the panel off (but keeps
  the board powered). See `02-backlight-dim` for dimming via PWM.
- **Primary swatches in phase 2** — the `named[]` array. Add or
  remove entries; the code computes slot widths automatically.
- **Text sizes in phase 4** — the loop `for (int s = 1; s <= 4; s++)`.
  Push it to 6 and you'll see glyphs overflow the screen — a useful
  lesson in itself.

No `secrets.h`; no network; no touch. Just the display.

## Expected result

On the serial console (`pio device monitor`):

```
=== 01-display-basics ===
```

On the screen, starting from power-on:

1. About 1.5 seconds of garbage pattern (or whatever the panel's RAM
   held, if you've flashed other sketches to this board before).
2. A brief black screen.
3. Four rotation screens, each about 1.5 seconds, with different
   background colors and an up-arrow pointing to the top of the
   panel in that orientation.
4. A colors screen: row of named primaries, gradient, grayscale.
5. A shapes screen: outlined + filled line/rect/circle/triangle.
6. A text screen: four font sizes, three datum demonstrations.
7. "ready" banner for 2 seconds.
8. Loop back to step 3.
