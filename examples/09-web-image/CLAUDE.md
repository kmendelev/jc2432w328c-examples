# 09-web-image — flash and run

WiFi + HTTPS GET + JPEG decode + render. No touch.

## First-time setup

**Before `pio run`**, create `src/secrets.h` from the template:

```bash
cp src/secrets.h.example src/secrets.h
```

Edit `src/secrets.h` and set:

```c
#define WIFI_SSID     "your-2.4GHz-network"
#define WIFI_PASSWORD "your-password"
// IMAGE_URL has a sensible default (resized dachshund); change
// only if you want a different image.
```

The default `IMAGE_URL` requests a 320×240 JPEG from Petfinder's
Fastly CDN. Any baseline JPEG accessible to the device works.

The real `secrets.h` is gitignored; the `.example` is what's
checked in.

## Build and flash

From inside this directory:

```bash
pio run -t upload -t monitor
```

The first build pulls `JPEGDEC` (~50 KB of source). After that,
rebuilds are fast.

See [`../CLAUDE.md`](../CLAUDE.md) for port-selection notes.

## What you should see

Serial:

```
=== 09-web-image ===
WiFi.begin("your-network", ...)
associated: IP=192.168.1.42, RSSI=-37
GET https://...
HTTP 200
Content-Length: 18911 bytes (free heap: 182932)
JPEG: 320x240, subsampling=34
scale=0 -> 320x240
decoded in 88 ms
```

On the screen, in order:

1. Yellow `CONNECTING` → `FETCHING` → `DECODING` text in the
   middle of the panel.
2. The decoded JPEG fills the screen — full 320×240 if you used
   the default URL.
3. No further updates; the sketch idles in `loop()`. Press the
   reset button to fetch again.

## If something is wrong

- **Build error: `'File' does not name a type`** — `<FS.h>` is
  missing or comes after `<JPEGDEC.h>`. Order is required.
- **Build error: `JPEGDEC.h: No such file or directory`** —
  PlatformIO didn't pull the lib. Run `pio pkg install` and
  rebuild.
- **`HTTP 200` then `openRAM failed`** — fetched data isn't a
  baseline JPEG. Try a different URL.
- **Image renders with wrong colors** — `setSwapBytes(true)` was
  removed. ST7789 is big-endian RGB565; ESP32 is little-endian.
- **`malloc failed`** — the JPEG is bigger than free heap. Use
  the resize query (`?width=320` for Fastly-fronted images).
- **`stream stalled`** — the connection paused longer than the
  timeout. Marginal WiFi signal, or a CDN hiccup. Reset and try
  again.
