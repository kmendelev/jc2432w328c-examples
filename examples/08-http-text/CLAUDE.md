# 08-http-text — flash and run

WiFi + HTTPS GET + JSON parsing + dashboard render. No touch.

## First-time setup

**Before `pio run`**, create `src/secrets.h` from the template:

```bash
cp src/secrets.h.example src/secrets.h
```

Edit `src/secrets.h` and set:

```c
#define WIFI_SSID     "your-2.4GHz-network"
#define WIFI_PASSWORD "your-password"
#define WEATHER_LAT   "37.7749"
#define WEATHER_LON   "-122.4194"
#define WEATHER_LABEL "San Francisco"
```

The real `secrets.h` is gitignored; the `.example` is what's
checked in. WiFi credentials are typically the same as in
`07-ntp-clock`.

No API key needed — Open-Meteo is free for anonymous use.

## Build and flash

From inside this directory:

```bash
pio run -t upload -t monitor
```

The first build pulls `ArduinoJson 7.x` (~150 KB of source). After
that, rebuilds are fast.

See [`../CLAUDE.md`](../CLAUDE.md) for port-selection notes.

## What you should see

Serial:

```
=== 08-http-text ===
WiFi.begin("your-network", ...)
associated: IP=192.168.1.42, RSSI=-43
GET https://api.open-meteo.com/v1/forecast?latitude=...
HTTP 200
parsed: 11.6C 87% 15.0km/h code=0 at 23:30
```

On the screen:

1. Green header bar `WEATHER * San Francisco * RSSI dBm`.
2. White temperature on the left, cyan condition label on the right.
3. Grey humidity + wind line below.
4. Footer counting down to the next refresh (5 min cadence).

Full description in [`README.md`](./README.md).

## If something is wrong

- **Build error: `secrets.h: No such file or directory`** — you
  skipped the setup step.
- **Build error: `ArduinoJson.h: No such file or directory`** —
  PlatformIO didn't pull the lib. Try `pio pkg install` from this
  directory and rebuild.
- **`HTTP 200` then `JSON parse failed: InvalidInput`** — the
  server is using chunked transfer encoding and the code switched
  back to `http.getStream()`. Use `http.getString()`.
- **Stuck on `FETCH FAILED * retrying...`** — outbound 443 blocked,
  DNS failure, or captive portal. Switch networks.
- **Temperature stays `--.-C`** — first fetch hasn't succeeded.
  Check the serial log; the retry runs every 15 s.
- **Numbers shift left and look truncated** — the temperature value
  has more digits than expected (e.g., `-12.3C` vs `7.5C`).
  `setTextPadding` covers that — if it doesn't, the `drawTemperature`
  padding constant has been shrunk.
