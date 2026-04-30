# 07-ntp-clock — flash and run

WiFi + NTP + timezone-aware clock display. No touch.

## First-time setup

**Before `pio run`**, create `src/secrets.h` from the template:

```bash
cp src/secrets.h.example src/secrets.h
```

Edit `src/secrets.h` and set:

```c
#define WIFI_SSID     "your-2.4GHz-network"
#define WIFI_PASSWORD "your-password"
#define TIMEZONE      "PST8PDT,M3.2.0,M11.1.0"   // see README.md for more
```

The real `secrets.h` is gitignored; the `.example` is the one that's
checked in.

The default NTP servers (`pool.ntp.org`, `time.nist.gov`,
`time.google.com`) work everywhere outbound UDP/123 is allowed. No
need to change them unless you have a local NTP server.

## Build and flash

From inside this directory:

```bash
pio run -t upload -t monitor
```

See [`../CLAUDE.md`](../CLAUDE.md) for port-selection notes.

## What you should see

Serial:

```
=== 07-ntp-clock ===
WiFi.begin("your-network", ...)
associated: IP=192.168.1.42, RSSI=-57
NTP: configTzTime issued; waiting for first sync
NTP: synced
```

On the screen, in order:

1. Navy header turns yellow `CONNECTING to WiFi...`, then yellow
   `CONNECTED * syncing time...`, then green
   `CONNECTED * sync ok * -57 dBm`.
2. Big white `HH:MM:SS` numerals appear in the middle and tick once a
   second.
3. Cyan `Wed 2026-04-29` date line below.
4. Dark-grey `TZ: ...` line at the bottom.

Full description in [`README.md`](./README.md).

## If something is wrong

- **Build error: `secrets.h: No such file or directory`** — you
  skipped the setup step. Copy `src/secrets.h.example` to
  `src/secrets.h` and fill in credentials + TZ.
- **`WIFI FAILED * rebooting in 5s`** — same as `06-wifi-connect`:
  wrong SSID/password or weak signal.
- **`NTP FAILED * rebooting in 5s`** — outbound UDP/123 is blocked
  or DNS can't resolve the NTP servers. Try a different network
  (phone hotspot is a quick test).
- **Time is wrong by an integer number of hours** — `TIMEZONE`
  string is wrong or has the wrong sign. POSIX TZ uses the offset
  from local *to* UTC, so US Pacific is `PST8PDT`, not `PST-8PDT`.
- **Clock numerals flicker** — they shouldn't; the example uses
  `setTextPadding` + only-redraw-on-change. If they do, the build
  pulled a different TFT_eSPI version. Pinned to `2.5.43` in
  `platformio.ini`.
