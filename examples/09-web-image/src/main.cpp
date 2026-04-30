// 09-web-image
//
// Fetch a JPEG over HTTPS, decode it with JPEGDEC, push it to the
// display MCU-by-MCU. This is the rendering-focused example: the
// fetch is straightforward, the interesting work is the decoder
// callback and getting the byte order right.
//
// Pipeline:
//   HTTPS GET -> heap buffer -> JPEGDEC.openRAM -> decode()
//                                                    |
//                                                    v
//                                          drawMCU() per 16x16 tile
//                                                    |
//                                                    v
//                                          tft.pushImage()
//
// Knobs the example highlights:
//   - JPEGDEC works on a fully-buffered JPEG in RAM. We must
//     allocate enough heap to hold the compressed bytes.
//   - JPEGDEC supports 1/2, 1/4, 1/8 scaling at decode time
//     (DCT-domain, free), enabling oversized images on tiny RAM.
//   - The default JPEGDEC pixel order is little-endian RGB565,
//     which the ST7789 panel reads as garbled colors. Either
//     tft.setSwapBytes(true) or jpeg.setPixelType(RGB565_BIG_ENDIAN)
//     fixes it. We use the first; it's a single line.
//
// Note on includes: FS.h must come before JPEGDEC.h. JPEGDEC's
// header references fs::File from the Arduino filesystem layer
// even though we don't use file I/O here. Skipping FS.h gives a
// "File does not name a type" build error.

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <FS.h>
#include <JPEGDEC.h>
#include <TFT_eSPI.h>
#include "secrets.h"

static TFT_eSPI tft;
static JPEGDEC jpeg;

static constexpr int SCREEN_W = 320;
static constexpr int SCREEN_H = 240;

static constexpr uint32_t WIFI_TIMEOUT_MS  = 20000;
static constexpr uint32_t HTTP_TIMEOUT_MS  = 15000;

// Where to draw the decoded image — set by setup() after we know
// the (possibly scaled) dimensions, then read by drawMCU().
static int g_offsetX = 0;
static int g_offsetY = 0;

// ---- chrome / status text ----------------------------------------------

static void showStatus(const char* msg, uint16_t color = TFT_WHITE) {
    tft.fillRect(0, SCREEN_H / 2 - 14, SCREEN_W, 28, TFT_BLACK);
    tft.setTextColor(color, TFT_BLACK);
    tft.setTextSize(2);
    tft.setTextDatum(MC_DATUM);
    tft.drawString(msg, SCREEN_W / 2, SCREEN_H / 2);
    tft.setTextDatum(TL_DATUM);
}

// ---- WiFi --------------------------------------------------------------

static bool connectWiFi() {
    WiFi.mode(WIFI_STA);
    WiFi.disconnect(true, true);
    delay(100);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    Serial.printf("WiFi.begin(\"%s\", ...)\n", WIFI_SSID);

    uint32_t start = millis();
    while (WiFi.status() != WL_CONNECTED) {
        if (millis() - start > WIFI_TIMEOUT_MS) return false;
        delay(100);
    }
    Serial.printf("associated: IP=%s, RSSI=%d\n",
                  WiFi.localIP().toString().c_str(), WiFi.RSSI());
    return true;
}

// ---- HTTPS fetch into a heap buffer ------------------------------------
//
// Returns nullptr on failure. On success, *outLen is the body size
// in bytes; the caller owns the returned malloc'd buffer.
//
// We require Content-Length here. Open-Meteo (08) used chunked
// encoding and we paid the String-decode cost; for a binary JPEG
// that would be uglier. Fortunately Fastly serves images with a
// known length.
static uint8_t* fetchToBuffer(const char* url, size_t* outLen) {
    *outLen = 0;
    Serial.printf("GET %s\n", url);

    WiFiClientSecure client;
    client.setInsecure();
    client.setTimeout(HTTP_TIMEOUT_MS / 1000);

    HTTPClient http;
    http.setTimeout(HTTP_TIMEOUT_MS);
    if (!http.begin(client, url)) {
        Serial.println("http.begin failed");
        return nullptr;
    }

    int status = http.GET();
    Serial.printf("HTTP %d\n", status);
    if (status != HTTP_CODE_OK) {
        http.end();
        return nullptr;
    }

    int len = http.getSize();
    if (len <= 0) {
        Serial.printf("unexpected Content-Length: %d\n", len);
        http.end();
        return nullptr;
    }
    Serial.printf("Content-Length: %d bytes (free heap: %u)\n",
                  len, ESP.getFreeHeap());

    uint8_t* buf = (uint8_t*)malloc(len);
    if (!buf) {
        Serial.println("malloc failed — image too big for heap");
        http.end();
        return nullptr;
    }

    // Drain the stream. readBytes can return short on slow networks;
    // loop until we've got the whole body or the connection drops.
    WiFiClient* stream = http.getStreamPtr();
    size_t total = 0;
    uint32_t lastProgress = millis();
    while (http.connected() && total < (size_t)len) {
        size_t avail = stream->available();
        if (avail) {
            int n = stream->readBytes(buf + total, avail);
            if (n > 0) {
                total += n;
                lastProgress = millis();
            }
        } else {
            if (millis() - lastProgress > HTTP_TIMEOUT_MS) {
                Serial.println("stream stalled");
                free(buf);
                http.end();
                return nullptr;
            }
            delay(2);
        }
    }
    http.end();

    if (total != (size_t)len) {
        Serial.printf("short read: got %u of %d\n", (unsigned)total, len);
        free(buf);
        return nullptr;
    }

    *outLen = total;
    return buf;
}

// ---- JPEGDEC callback --------------------------------------------------
//
// JPEGDEC walks the image MCU-by-MCU (typically 16x16 px each) and
// calls this for each tile of decoded pixels. iWidth/iHeight can be
// less than 16 at the right and bottom edges. pPixels is RGB565 in
// CPU byte order — TFT_eSPI is told once via setSwapBytes(true) to
// swap on the way out.
static int drawMCU(JPEGDRAW* p) {
    tft.pushImage(p->x + g_offsetX,
                  p->y + g_offsetY,
                  p->iWidth, p->iHeight,
                  p->pPixels);
    return 1;  // 1 = continue, 0 = abort decode
}

// ---- decode + render ---------------------------------------------------

static void renderImage(uint8_t* buf, size_t len) {
    if (!jpeg.openRAM(buf, len, drawMCU)) {
        Serial.println("openRAM failed (not a JPEG? progressive?)");
        showStatus("BAD JPEG", TFT_RED);
        return;
    }

    int w = jpeg.getWidth();
    int h = jpeg.getHeight();
    Serial.printf("JPEG: %dx%d, subsampling=%d\n",
                  w, h, jpeg.getSubSample());

    // Pick the smallest scale factor that fits in 320x240. JPEGDEC
    // can shrink by 2x, 4x, or 8x for free during decode (it skips
    // the high-frequency DCT coefficients).
    int scale = 0;
    int outW = w, outH = h;
    if (outW > 2 * SCREEN_W || outH > 2 * SCREEN_H) {
        scale = JPEG_SCALE_EIGHTH; outW = w / 8; outH = h / 8;
    } else if (outW > SCREEN_W || outH > SCREEN_H) {
        scale = JPEG_SCALE_QUARTER; outW = w / 4; outH = h / 4;
        if (outW <= SCREEN_W && outH <= SCREEN_H) {
            // /4 fits, but maybe /2 also fits and looks better
            if (w / 2 <= SCREEN_W && h / 2 <= SCREEN_H) {
                scale = JPEG_SCALE_HALF; outW = w / 2; outH = h / 2;
            }
        }
    }
    Serial.printf("scale=%d -> %dx%d\n", scale, outW, outH);

    // Center on screen.
    g_offsetX = (SCREEN_W - outW) / 2;
    g_offsetY = (SCREEN_H - outH) / 2;
    if (g_offsetX < 0) g_offsetX = 0;
    if (g_offsetY < 0) g_offsetY = 0;

    // The byte-swap line. Skip it and you get a colorful but very
    // wrong rendering — easy to debug visually.
    tft.setSwapBytes(true);

    uint32_t t0 = millis();
    if (!jpeg.decode(0, 0, scale)) {
        Serial.println("decode() failed");
        showStatus("DECODE FAILED", TFT_RED);
    } else {
        uint32_t dt = millis() - t0;
        Serial.printf("decoded in %u ms\n", dt);
    }
    jpeg.close();
    tft.setSwapBytes(false);
}

// ---- main --------------------------------------------------------------

void setup() {
    Serial.begin(115200);
    delay(400);
    Serial.println("\n=== 09-web-image ===");

    tft.init();
    tft.setRotation(1);
    pinMode(27, OUTPUT);
    digitalWrite(27, HIGH);
    tft.fillScreen(TFT_BLACK);

    showStatus("CONNECTING", TFT_YELLOW);
    if (!connectWiFi()) {
        showStatus("WIFI FAILED", TFT_RED);
        Serial.println("WiFi failed; halting");
        while (true) delay(1000);
    }

    showStatus("FETCHING", TFT_YELLOW);
    size_t len = 0;
    uint8_t* buf = fetchToBuffer(IMAGE_URL, &len);
    if (!buf) {
        showStatus("FETCH FAILED", TFT_RED);
        while (true) delay(1000);
    }

    showStatus("DECODING", TFT_YELLOW);
    renderImage(buf, len);
    free(buf);
    Serial.printf("free heap after decode: %u\n", ESP.getFreeHeap());
}

void loop() {
    delay(1000);
}
