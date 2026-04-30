# 09 — Web image (JPEG fetch + decode + render)

## What this teaches

The full pipeline from a URL to pixels on the panel. Three new
ideas on top of `08-http-text`:

1. **Buffering a binary HTTP response.** Text APIs play nicely with
   `getString()`. Binary payloads (JPEG, PNG, …) want raw bytes and
   a known length. We use `getStreamPtr()` + `getSize()` and read
   into a malloc'd heap buffer.
2. **JPEG decode on a microcontroller.** JPEGDEC by Larry Bank
   (`bitbank2/JPEGDEC`) decodes one MCU (16×16 px tile) at a time
   and calls a user callback for each. No full-image framebuffer
   — we push tiles directly to the display.
3. **Byte-order surprises.** ST7789 expects big-endian RGB565; the
   ESP32 stores RGB565 little-endian. JPEGDEC outputs in CPU order.
   Without a single line — `tft.setSwapBytes(true)` — colors come
   out scrambled. The error is visual, not a build failure.

This is the example that's most likely to trip you up. Fetching is
the easy part — rendering is where it goes wrong. Common failures:
the image fetches successfully but the panel stays black; or it
renders but with scrambled colors; or it tears across the screen.
All three have specific fixes spelled out below.

## Setup

```bash
cp src/secrets.h.example src/secrets.h
# then edit src/secrets.h:
#   WIFI_SSID, WIFI_PASSWORD     — same as 06/07/08
#   IMAGE_URL                    — defaults to resized dachshund
```

The default URL hits Petfinder's Fastly CDN with image-resize
query parameters, asking for a 320×240 JPEG. If you point the URL
at any other JPEG (your own host, a different stock image, etc.)
the example still works — JPEGDEC's `1/2`, `1/4`, `1/8` scale
factors fit oversized images at decode time.

JPEG must be **baseline**, not progressive. Most cameras and CDNs
emit baseline by default; if your image fails to open, that's the
likely cause.

## How it works

### The pipeline at a glance

```
        Fastly                 ESP32 heap            JPEGDEC                 ST7789
     +----------+    HTTPS    +-----------+        +---------+   pushImage  +-------+
     |  18 KB   | ----------> | uint8_t * | -----> | decoder | -----------> | panel |
     |  JPEG    |             | (malloc)  |        |  (RAM)  |              |       |
     +----------+             +-----------+        +---------+              +-------+
                                                        |
                                                  drawMCU() called
                                                  per 16x16 tile
```

JPEGDEC needs the *whole* compressed JPEG in memory before it can
decode. It doesn't stream the input. It does stream the output,
calling our callback once per MCU.

### Fetching binary data

The 08 example used `http.getString()`. That's wrong here: a
`String` of binary bytes works on ESP32 in practice (the class
tracks length explicitly) but it costs an extra copy on the heap
right when we're trying to budget tightly.

Instead:

```cpp
WiFiClient* stream = http.getStreamPtr();
uint8_t* buf = (uint8_t*)malloc(len);

while (http.connected() && total < len) {
    size_t avail = stream->available();
    if (avail) total += stream->readBytes(buf + total, avail);
    else delay(2);
}
```

Two details that matter:

- **Loop until done, not until empty.** `available()` is a
  point-in-time check; on a slow network it can return 0 even
  while the connection is healthy. The loop respects
  `http.connected()` and tracks total bytes against
  `Content-Length`.
- **Stall timeout.** If progress stops for `HTTP_TIMEOUT_MS`,
  bail. Without this the loop can hang on a half-closed socket.

### Decoding with JPEGDEC

```cpp
JPEGDEC jpeg;
jpeg.openRAM(buf, len, drawMCU);

int w = jpeg.getWidth();   // image dimensions in pixels
int h = jpeg.getHeight();

// Pick a free DCT-domain scale factor that fits 320x240.
int scale = 0;
if (w > 320 || h > 240) scale = JPEG_SCALE_HALF;
// (1/4 and 1/8 also exist, for very large originals)

tft.setSwapBytes(true);
jpeg.decode(0, 0, scale);
jpeg.close();
tft.setSwapBytes(false);
```

The `JPEG_SCALE_*` flags ride along inside the JPEG decompressor
itself — no separate scaling pass. They cost almost nothing
because they just discard the high-frequency DCT coefficients.

The `decode()` first two args are an x/y offset *into the JPEG*,
not the screen — usually 0, 0. Per-tile screen offsets are added
inside the callback.

### The callback

```cpp
static int drawMCU(JPEGDRAW* p) {
    tft.pushImage(p->x + g_offsetX,
                  p->y + g_offsetY,
                  p->iWidth, p->iHeight,
                  p->pPixels);
    return 1;
}
```

`p->x` and `p->y` are the MCU's position *inside the decoded
image* (in screen coordinates after scaling). `g_offsetX/Y`
center the image on the panel — for a 320×240 image both are 0;
for a 200×150 image they're 60 and 45.

Returning 1 tells JPEGDEC to keep going. Return 0 to abort early
(e.g., if you want to render only the top half).

### The byte-swap line

```cpp
tft.setSwapBytes(true);
```

This is one line that turns garbled blue/green slop into a
correct image. Why?

- An RGB565 pixel `0xF800` is "pure red". On the ESP32 (little-
  endian) those two bytes sit in memory as `0x00 0xF8`.
- TFT_eSPI's DMA path sends bytes to the panel MSB-first per
  pixel: `0x00 0xF8`. The ST7789 reads that as `0x00F8`, which
  decodes to a dim cyan-ish blue.
- `setSwapBytes(true)` makes TFT_eSPI swap the two bytes per
  pixel on the way out, so the panel actually sees `0xF8 0x00`
  (red).

Equivalent fix on the JPEGDEC side: `jpeg.setPixelType(RGB565_BIG_ENDIAN)`.
Pick one; doing both un-fixes the problem.

## Things to notice

- **Heap budget.** A 320×240 baseline JPEG is ~15–25 KB; on this
  board you have ~180 KB of free heap by the time fetch starts —
  ~10× headroom. A 1 MB photo would *not* fit. Either resize
  server-side (the default URL does) or get something bigger to
  decode the JPEG (PSRAM-equipped boards can hold megapixel
  images).
- **Decode time scales with output pixels, not input bytes.** A
  320×240 image decodes in ~80 ms. A 4368×2912 image with
  `JPEG_SCALE_EIGHTH` (output 546×364, then cropped/centered)
  takes about the same time — the entropy decode runs over the
  whole image but the IDCT and pushImage paths are way smaller.
  Try it.
- **Subsampling.** `jpeg.getSubSample()` returns 32 or 34 for
  the common YCbCr 4:2:0 layouts; for our purposes it's
  informational. If you ever decode greyscale JPEGs the value
  changes; just FYI.
- **No full framebuffer.** The full 320×240 RGB565 buffer would
  be 153 KB — close to the heap. We never need it because
  pushImage hands tiles to the panel directly. This is *the*
  reason JPEGDEC's MCU-callback design exists.

## Customization

In `src/main.cpp`:

- **`renderImage`'s scale-selection logic** — currently picks the
  smallest factor that fits inside 320×240. You could switch to
  largest-that-still-fits (cover-style crop), or always render at
  scale 0 with `pushImage` clipping at panel edges (no resize,
  off-screen pixels are dropped by TFT_eSPI's clip rect).
- **`drawMCU`** — instead of pushImage, you could process pixels
  (apply a sepia tint, threshold to monochrome, draw to a
  ring-buffer) and then push. The callback runs in the same
  task as `loop()`; treat it like a tight inner loop.

In `src/secrets.h`:

- **Different URL.** Try a JPEG of any size. Watch the
  `JPEG: WxH` line in the serial log change and the scale factor
  follow it.
- **Self-host the image.** A NAS or a python `http.server` on
  your LAN serves JPEGs over plain HTTP. Change `IMAGE_URL` and
  swap `WiFiClientSecure` for `WiFiClient` (+ drop
  `setInsecure`); HTTP fetches are simpler.

## Expected result

Serial:

```
=== 09-web-image ===
WiFi.begin("your-network", ...)
associated: IP=192.168.1.42, RSSI=-37
GET https://consumer-cms.petfinder.com/.../Dachshund%20Long%20Haired%20-%202.jpg?width=320&height=240&fit=crop
HTTP 200
Content-Length: 18911 bytes (free heap: 182932)
JPEG: 320x240, subsampling=34
scale=0 -> 320x240
decoded in 88 ms
free heap after decode: 229044
```

On the screen:

1. Briefly: yellow `CONNECTING`, then `FETCHING`, then `DECODING`.
2. The image fills the panel — a long-haired dachshund cropped to
   320×240 if you used the default URL.
3. No further updates; the sketch idles in `loop()`.

## If something is wrong

- **Build error: `'File' does not name a type`** — `<FS.h>` is
  missing or comes after `<JPEGDEC.h>`. JPEGDEC's header
  references `fs::File` even though we don't use file I/O. Put
  `#include <FS.h>` *before* `#include <JPEGDEC.h>`.
- **`openRAM failed`** — the file isn't a baseline JPEG. Most
  often: it's a progressive JPEG, a PNG with the wrong file
  extension, or a hotlink-protected URL returning HTML.
- **Image renders but colors are wrong (red↔blue, weird tinting)**
  — `setSwapBytes(true)` was missed or got reverted. Re-check the
  decode block.
- **Image renders but is offset weirdly** — `g_offsetX/Y` are
  set wrong, or you're returning the JPEG's natural size and not
  applying the scale-factor reduction. Compare with the serial
  `scale=N -> WxH` line.
- **Decode succeeds in serial but the panel stays black** — most
  likely a TFT init issue (this is the only example in the set
  that reuses the same board sequence as the rest, so this would
  surprise me). Try the default URL first; if that works, the
  fault is elsewhere in the pipeline.
- **`malloc failed`** — the JPEG is too big. Use a smaller URL
  or add `?width=320` to it (works on Fastly-fronted images).
