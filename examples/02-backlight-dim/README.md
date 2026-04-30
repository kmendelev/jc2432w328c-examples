# 02 — Backlight dim

## What this teaches

The backlight on the JC2432W328C is just a GPIO (27). This example
replaces the usual `digitalWrite(27, HIGH)` with an 8-bit PWM driven
by the ESP32's `ledc` peripheral, sweeping the brightness from 0 to
255 and back while displaying the current level.

Three lessons in one:

1. **The `ledc` API** — setup a channel, attach a pin, write duty
   cycles. This is how every ESP32 PWM works, not just the backlight.
2. **Why PWM doesn't flicker on your eyes** — 5000 Hz is well above
   the refresh rate of the LCD panel itself, so the backlight drive
   is effectively DC at human timescales.
3. **Backlight as a first-class output** — knowing you can dim it
   opens the door to power-save modes, auto-brightness tied to the
   LDR (if present), or fading between UI states.

## How it works

### One-time setup

```cpp
ledcSetup(BL_CHANNEL, BL_FREQ_HZ, BL_RESOLUTION);
ledcAttachPin(BL_PIN, BL_CHANNEL);
```

`ledcSetup` configures channel 0 to output a 5000 Hz, 8-bit PWM — so
the duty cycle you write later ranges 0..255. `ledcAttachPin` then
routes that channel's output to GPIO 27. You never touch `pinMode(27,
OUTPUT)` — `ledc` takes the pin over.

The ESP32 has 16 `ledc` channels across 4 timers (8 per timer on
original ESP32). Each channel has independent duty; channels sharing
a timer share frequency. For a single LED you can pick any channel;
the example uses 0.

### The sweep

Each loop iteration:

```cpp
setBacklight(level);   // -> ledcWrite(BL_CHANNEL, level)
drawLevel(level);      // updates the number + progress bar on screen
delay(8);
```

That's it. The progress bar is filled with a green-to-yellow gradient
computed per level; it's just decoration but makes the current value
visible at a glance.

### Why we skip `TFT_BL` in `platformio.ini`

TFT_eSPI can manage the backlight pin for you (`-D TFT_BL=27 -D
TFT_BACKLIGHT_ON=HIGH`), but its implementation does `digitalWrite`s
during `init()`. If we also attach the pin to `ledc`, the two drivers
fight over who owns GPIO 27 and you'll either flicker or lose
control. Leaving `TFT_BL` undefined tells TFT_eSPI "not my pin" and
lets our `ledc` setup be the sole owner.

## Things to notice

- **Pick your PWM frequency carefully.** Below ~200 Hz you'll see
  flicker, especially in peripheral vision. Above 5 kHz is silent
  and smooth. Going much higher than 20 kHz starts limiting your
  duty-cycle resolution because the ESP32 `ledc` timer has to pick
  between frequency and bit depth.
- **`ledc` duty is *always* an integer.** 8-bit resolution = 256
  steps. If you want 0..100 for a percent knob, rescale at the API
  boundary: `duty = pct * 255 / 100`. Don't try to "make up"
  fractional steps.
- **The panel stays fully operational at duty = 0.** The ESP32 is
  still writing pixels via HSPI; the LCD is just invisible because
  the backlight is off. Turn the dial back up and whatever drew
  while dark is already there. This is how you do blink effects
  without flickering the pixel content.
- **One cycle takes ~4 seconds here.** 256 steps × 8 ms × 2
  directions. Shorter delay = faster sweep; lower delay bounds are
  set by the SPI traffic to the screen (which happens during every
  `drawLevel`), not by `ledc` itself.

## Customization

Near the top of `src/main.cpp`:

- `BL_FREQ_HZ` — PWM frequency. Try 100 (visible flicker), 1000
  (subtle shimmer on camera), 5000 (silent — default), 20000
  (overkill).
- `BL_RESOLUTION` — 1..16 bits. Lower = coarser steps; higher uses
  more of the `ledc` timer budget. 8 is the sweet spot for a single
  LED.
- `STEP_DELAY_MS` in `loop()` — how long to dwell on each duty
  level. Lower → faster sweep.
- The sweep waveform itself — replace the two `for` loops with a
  sine, a square, or a random walk to see different visual behaviors.

No `secrets.h`; no network; no touch.

## Expected result

Serial:

```
=== 02-backlight-dim ===
ledc on GPIO 27, channel 0, freq 5000 Hz, 8-bit duty
sweeping backlight...
```

On the screen:

- Title "backlight PWM" near the top, configuration details below.
- A big "`NNN / 255   NN%`" readout in the middle that updates every
  ~8 ms.
- A progress bar underneath the readout, filled green/yellow from
  the left.
- The entire display smoothly dims from full bright down to
  completely off, then back up, on a ~4-second cycle.
- At the darkest point, you can still see faint contents if you
  look closely — that's the LCD itself; the backlight only affects
  how brightly those pixels are lit.
