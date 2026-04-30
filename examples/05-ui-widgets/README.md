# 05 — UI widgets

## What this teaches

A reusable `Button` widget (≈ 60 lines) and the glue code that turns
a row of buttons into an app: hit-testing, press-highlight animation,
and wiring taps to per-button actions.

The demo is a counter: four buttons (`-`, `+`, `Reset`, `Color`)
modify a number shown in a chosen color. It's mundane on purpose —
the point is the widget mechanics, not the app.

## How it works

### The `Button` struct

`src/button.h` contains a single `Button` struct plus a `ButtonStyle`
for colors. A button is "dumb" on purpose:

- **No internal state.** `Button` doesn't remember whether it's
  pressed, toggled, or selected. Those concepts vary between apps
  (a toggle button flips on PRESS; a momentary fires on PRESS; a
  latched radio button cares about group membership). Baking any
  one of them in would force every consumer into the same idiom.
- **Two operations:** `hit(sx, sy)` tests whether a screen
  coordinate falls inside the button's rect; `draw(tft, active)`
  renders it in either the idle or "active" style.
- **The caller owns semantics.** This example uses a single pointer
  (`g_pressedBtn`) to remember the currently-held button, and
  redraws it `active` on PRESS and idle on LIFT. That's one line of
  state per app instead of a state machine inside each widget.

### Press-highlight

On every PRESS we call `button.draw(tft, /*active=*/true)` before
firing the action, then `draw(tft, /*active=*/false)` on LIFT. This
gives a visible "push" feedback — blue fill + white border while
held, grey fill + black border when idle — without needing any
animation timers. Total cost: two redraws per tap.

Note: actions fire on PRESS, not on LIFT. That's a deliberate choice
for a counter (tap = increment). A "confirm dialog" would do the
opposite (fire on LIFT, only if LIFT still lands inside the button).
You can tell which you want by asking: *can the user cancel by
dragging off?* Yes → fire on LIFT. No → fire on PRESS.

### Numeric-display flicker-free update

The counter readout uses the same `setTextPadding` pattern from
example 02: a fixed-width padded `drawString` overwrites the old
value in one pass. With a 4× font and rapidly changing numbers, any
redraw gap would be visible as flicker.

### Layout math

Button positions are computed with `constexpr` chains:

```cpp
static constexpr int X_MINUS = X0;
static constexpr int X_PLUS  = X_MINUS + BTN_W_SMALL + GUTTER;
static constexpr int X_RESET = X_PLUS  + BTN_W_SMALL + GUTTER;
static constexpr int X_COLOR = X_RESET + BTN_W_MED   + GUTTER;
```

No "magic number" x-coordinates scattered through the file. Change
`BTN_W_SMALL` or `GUTTER` and every button adjusts.

## Things to notice

- **CONTACT events are ignored on purpose.** The `loop()` only
  handles PRESS and LIFT; moving your finger while held doesn't
  fire anything. Try adding a `CONTACT` handler that fires an
  action on repeat every 200 ms, and you get a "hold to auto-repeat"
  `+` button — see the Customization section.
- **Dragging off a button cancels nothing.** Because actions fire
  on PRESS, by the time you drag off you've already incremented the
  counter. The LIFT just clears the highlight. If you want
  drag-to-cancel semantics, move the action to LIFT and check that
  the lift-point is still inside the same button.
- **One button held at a time.** The demo assumes a single finger;
  there's no tracking for multiple simultaneous buttons because the
  CST816 only reports one finger at a time anyway. Multi-touch
  would need a different touch controller.
- **The `Button` struct uses aggregate initialization.** `Button
  btnMinus{X_MINUS, ROW_Y, BTN_W_SMALL, BTN_H, "-"}` — easy to read,
  no constructor. Fields default-initialize from `ButtonStyle{}`.

## Customization

Near the top of `src/main.cpp`:

- **`COLORS[]`** — the cycle list for the `Color` button. Add as
  many as you like.
- **Button positions / sizes** — change `X0`, `GUTTER`, `BTN_W_*`,
  `BTN_H`, `ROW_Y`. The rest recomputes automatically.
- **Per-button style** — each `Button` has a `style` member. To
  make `Reset` destructive-looking, e.g.:
  ```cpp
  btnReset.style.fill       = TFT_MAROON;
  btnReset.style.fillActive = TFT_RED;
  ```
  before calling `drawAll()`.

Two small extensions you might try:

1. **Add a "hold to repeat" for `+` / `-`.** In the `CONTACT` case
   of `loop()`, if `g_pressedBtn == &btnPlus` and more than 200 ms
   have passed since the last fire, call `onPlus()` again. Useful
   for scrolling through values quickly.

2. **Add a toggle button.** Keep a `bool g_bold = false`. On PRESS,
   set `g_bold = !g_bold; btnBold.draw(tft, g_bold);` — and use
   `g_bold` to pick between `setTextSize(4)` and `setTextSize(6)`
   in `drawCounter()`.

No `secrets.h`; no network.

## Expected result

Serial:

```
=== 05-ui-widgets ===
touch OK, chipID=0xB7
```

On the screen:

- "counter:" label on the left, the number `0` in red to its right.
- A row of four buttons: `-`, `+`, `Reset`, `Color`.
- "color: red" at the bottom.

Each button, when held, fills blue with a white border. The counter
updates instantly. Each `Color` tap cycles the counter's color and
the label text.
