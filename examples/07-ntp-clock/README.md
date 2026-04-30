# 07 — NTP clock

## What this teaches

A wall-clock that's right to the second: associate to WiFi, sync the
system clock from an NTP pool, apply a POSIX timezone (with DST
rules), and render big numerals on the panel.

Three new ideas on top of `06-wifi-connect`:

1. **SNTP (Simple NTP) on the ESP32.** It runs as a background task —
   you call `configTzTime()` once and the system time converges to
   network truth on its own.
2. **POSIX timezone strings.** A compact format that encodes both the
   offset and the DST rules. The ESP-IDF ships a vendored timezone
   database, so the same strings that work on Linux work here.
3. **Differential redraw at scale.** The clock changes once per second
   but the loop runs at 10 Hz. Comparing the formatted string against
   the last drawn value avoids tearing and spurious SPI traffic.

## Setup

You need both WiFi credentials *and* a timezone string:

```bash
cp src/secrets.h.example src/secrets.h
# then edit src/secrets.h
```

Fields in `secrets.h`:

```c
#define WIFI_SSID     "your-2.4GHz-network"
#define WIFI_PASSWORD "your-password"
#define TIMEZONE      "PST8PDT,M3.2.0,M11.1.0"
#define NTP_SERVER_1  "pool.ntp.org"
#define NTP_SERVER_2  "time.nist.gov"
#define NTP_SERVER_3  "time.google.com"
```

### POSIX timezone strings

The `TIMEZONE` value is a POSIX TZ string — the same format `/etc/TZ`
uses on a Unix system. Common values:

| String | Meaning |
|---|---|
| `UTC0` | UTC, no DST |
| `EST5EDT,M3.2.0,M11.1.0` | US Eastern (with DST) |
| `CST6CDT,M3.2.0,M11.1.0` | US Central |
| `MST7MDT,M3.2.0,M11.1.0` | US Mountain |
| `PST8PDT,M3.2.0,M11.1.0` | US Pacific |
| `GMT0BST,M3.5.0/1,M10.5.0` | UK |
| `CET-1CEST,M3.5.0,M10.5.0/3` | Central Europe |
| `JST-9` | Japan, no DST |

The format is `STD<offset>DST,<dst-start>,<dst-end>` where offset is
*subtracted* from local to get UTC (so the sign is opposite to what
you might expect — Pacific is `8`, not `-8`). DST rules `M3.2.0` mean
"month 3, week 2, day 0 (Sunday)" — the second Sunday of March.

`configTzTime()` parses this and the C library applies it on every
`localtime_r()` call. No manual offset arithmetic.

## How it works

### configTzTime, briefly

```cpp
configTzTime(TIMEZONE, NTP_SERVER_1, NTP_SERVER_2, NTP_SERVER_3);
```

Three things happen:

1. The TZ environment variable is set so `localtime_r()` knows the
   offset.
2. The IDF's SNTP background task starts, pointed at up to three
   servers in priority order.
3. The function returns *immediately*. System time is still 1970.

Time arrives later, asynchronously, when the first NTP packet
round-trips successfully. Typical latency: 1–3 seconds. We poll
`time(&now)` and treat `now > 2025-01-01 UTC` as "synced".

### State machine

```
boot -> WiFi connect -> configTzTime() -> wait for sync -> display loop
        (timeout = boot loop)             (timeout = boot loop)
```

The setup function bails to a reboot if either WiFi or NTP fails. The
display loop is the steady state — one path, no error handling, just
formatting and conditional draws.

### Differential redraw

Inside `loop()`:

```cpp
if (strcmp(hms, lastHms) != 0) {
    drawClock(hms);
    strcpy(lastHms, hms);
}
```

The clock string changes once per second; the date string changes
once per day. We poll at 10 Hz to keep latency low (the clock
appears to "tick" within 100 ms of the actual second), but only
write to the display when there's something new to show. Combined
with `setTextPadding`, this gives a stable, flicker-free numeric
readout — no full-region clear required.

The header (CONNECTED + RSSI) refreshes on its own 4-second timer
because RSSI does drift.

## Things to notice

- **The clock is monotonic but not authoritative.** Once the first
  NTP packet lands, the ESP32's RTC keeps ticking from its own
  crystal. Subsequent SNTP packets nudge it back into agreement
  every ~1 hour by default. If you yank the WiFi the time keeps
  running, just with a small drift — typically a few seconds per
  day.
- **The "year > 2024" check is a sentinel, not a precise sync test.**
  Before the first SNTP packet, `time()` returns seconds since 1970
  (a very small number). After, it's a real Unix timestamp (~`1.7e9`).
  Any threshold past 2024 distinguishes the two states.
- **POSIX TZ vs IANA names.** You can't use `America/Los_Angeles`
  here; only POSIX strings. They're terser but you have to encode
  the DST rules yourself. Wikipedia's *List of tz database time
  zones* has the IANA names; cross-reference to the GNU libc TZ
  format reference for the POSIX equivalent.
- **DST transitions just work.** When a DST boundary is crossed the
  next `localtime_r()` returns the new offset automatically. No
  reboot required.

## Customization

In `src/main.cpp`:

- **`HEADER_REFRESH_MS`** — how often RSSI updates. 4 s feels alive
  without being noisy.
- **Layout constants `CLOCK_Y` / `DATE_Y`** — vertical positions.
  Defaults are tuned for landscape 320×240 with a 24 px header bar.
- **`setTextSize(7)` for the clock** — TFT_eSPI's GLCD font scales
  cleanly at integer multiples; size 7 gives 42×56 px glyphs and
  fills the middle band. Sizes 5–8 all look reasonable.

In `src/secrets.h`:

- **NTP servers.** The defaults (NTP Pool + NIST + Google) cover
  Internet failure modes well. You can point at a local NTP server
  on your LAN if you have one — the IDF SNTP client doesn't care.
- **Timezone.** Change it and reflash to test DST behavior; you'll
  see the offset jump in real time.

## Expected result

Serial:

```
=== 07-ntp-clock ===
WiFi.begin("your-network", ...)
associated: IP=192.168.1.42, RSSI=-57
NTP: configTzTime issued; waiting for first sync
NTP: synced
```

On the screen:

1. Navy header bar across the top, briefly yellow:
   `CONNECTING to WiFi...` → `CONNECTED * syncing time...` → green
   `CONNECTED * sync ok * -57 dBm`.
2. Big white numerals in the middle, ticking once a second:
   `14:23:08`, `14:23:09`, …
3. Cyan date line below: `Wed 2026-04-29`.
4. Footer in dark grey: `TZ: PST8PDT,M3.2.0,M11.1.0`.

## If something is wrong

- **Stuck on `CONNECTING to WiFi...`** — same problem as `06`. Check
  `secrets.h`.
- **Stuck on `syncing time...`** — UDP port 123 outbound is blocked,
  or all three NTP servers are unreachable. Some captive-portal
  networks (hotels, conferences) block NTP. Try a phone hotspot.
- **Time is exactly 8 hours off (or 5, or 1)** — your `TIMEZONE`
  string is wrong. Double-check the sign convention: it's the
  offset *from local to UTC*, not *from UTC to local*.
- **DST transition didn't happen** — your TZ string omits DST rules
  or has them wrong. `PST8PDT` (no rules) defaults to US-style DST,
  but explicit rules are safer.
- **Clock jumps backwards by a small amount every hour or so** —
  expected. SNTP corrects RTC drift; if your local crystal runs
  fast, each correction nudges time back.
