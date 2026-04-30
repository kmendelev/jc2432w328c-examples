# 05-ui-widgets — flash and run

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
=== 05-ui-widgets ===
touch OK, chipID=0xB7
```

On the screen: a counter (initially `0` in red), a row of four buttons
(`-`, `+`, `Reset`, `Color`), and a "color: red" label at the bottom.
Tapping a button fills it blue for as long as your finger is held,
then returns to grey on release. See [`README.md`](./README.md) for
the full description.

## If something is wrong

- **Buttons don't respond** — check `touch OK, chipID=0xB7` appears
  on serial. If not, the I²C bring-up is failing; see
  [`../03-touch-basics/CLAUDE.md`](../03-touch-basics/CLAUDE.md).
- **Counter flickers when changing** — a modification broke the
  `setTextPadding` update; verify `drawCounter()` matches the repo.
- **Buttons render but highlight stays stuck after release** — the
  `LIFT` handler isn't running. Check that `CST816::LIFT` is wired
  to `handleLift()` in `loop()`.
- **Tapping a button activates a different one nearby** — coordinate
  transform is off. Verify with `03-touch-basics` first.
