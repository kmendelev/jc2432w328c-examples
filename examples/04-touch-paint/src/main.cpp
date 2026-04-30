// 04-touch-paint
//
// Fingerpaint on the JC2432W328C. Landscape 320x240.
//
//   +----------------------------------------------------+
//   | R | O | Y | G | C | B | M | CLR  |  <-- 30 px bar  |
//   +----+------------------------------+                |
//   |                                                    |
//   |                canvas (320 x 210)                  |
//   |                                                    |
//   +----------------------------------------------------+
//
// Tap a swatch to select; tap CLR to wipe the canvas; drag in the
// canvas to paint. Uses drawWideLine so fast drags produce a
// continuous stroke, not a trail of disconnected circles.

#include <Arduino.h>
#include <TFT_eSPI.h>
#include "cst816.h"

static TFT_eSPI tft;
static CST816   touch;

static constexpr int SCREEN_W = 320;
static constexpr int SCREEN_H = 240;
static constexpr int BAR_H    = 30;
static constexpr int CANVAS_Y = BAR_H;
static constexpr int CANVAS_H = SCREEN_H - BAR_H;

struct Swatch { uint16_t color; };
static const Swatch SWATCHES[] = {
    { TFT_RED     },
    { TFT_ORANGE  },
    { TFT_YELLOW  },
    { TFT_GREEN   },
    { TFT_CYAN    },
    { TFT_BLUE    },
    { TFT_MAGENTA },
};
static constexpr int N_SWATCH = sizeof(SWATCHES) / sizeof(SWATCHES[0]);
static constexpr int N_SLOTS  = N_SWATCH + 1;          // last slot = CLR
static constexpr int SLOT_W   = SCREEN_W / N_SLOTS;    // 40 px each
static constexpr int CLR_X    = N_SWATCH * SLOT_W;
static constexpr int CLR_W    = SCREEN_W - CLR_X;

static int g_swatchIdx  = 0;
static int g_brushRadius = 3;

// Drag-to-line state: remember the previous contact point so we can
// connect it to the current one with a wide line.
static bool g_havePrev = false;
static int  g_prevX = 0, g_prevY = 0;

static void drawBar() {
    for (int i = 0; i < N_SWATCH; i++) {
        int x = i * SLOT_W;
        tft.fillRect(x, 0, SLOT_W, BAR_H, SWATCHES[i].color);
        uint16_t border = (i == g_swatchIdx) ? TFT_WHITE : TFT_BLACK;
        tft.drawRect(x, 0, SLOT_W, BAR_H, border);
        if (i == g_swatchIdx) tft.drawRect(x + 1, 1, SLOT_W - 2, BAR_H - 2, TFT_WHITE);
    }
    // CLR button — a dark-grey slot with a centered "CLR" label. Using
    // MC_DATUM + drawString because the size-2 font overflows a 40 px
    // slot with cursor+print ("CL" + "R" wraps to a new line).
    tft.fillRect(CLR_X, 0, CLR_W, BAR_H, TFT_DARKGREY);
    tft.drawRect(CLR_X, 0, CLR_W, BAR_H, TFT_BLACK);
    tft.setTextColor(TFT_WHITE, TFT_DARKGREY);
    tft.setTextSize(2);
    tft.setTextDatum(MC_DATUM);
    tft.drawString("CLR", CLR_X + CLR_W / 2, BAR_H / 2);
    tft.setTextDatum(TL_DATUM);
}

static void clearCanvas() {
    tft.fillRect(0, CANVAS_Y, SCREEN_W, CANVAS_H, TFT_BLACK);
}

static void strokeTo(int x, int y) {
    uint16_t c = SWATCHES[g_swatchIdx].color;
    if (g_havePrev) {
        tft.drawWideLine(g_prevX, g_prevY, x, y, g_brushRadius * 2.0f, c, c);
    } else {
        tft.fillCircle(x, y, g_brushRadius, c);
    }
    g_prevX = x;
    g_prevY = y;
    g_havePrev = true;
}

static void handlePress(int sx, int sy) {
    if (sy < BAR_H) {
        int slot = sx / SLOT_W;
        if (slot >= 0 && slot < N_SWATCH) {
            g_swatchIdx = slot;
            drawBar();
        } else if (slot >= N_SWATCH) {
            clearCanvas();
        }
        g_havePrev = false;   // don't connect across the bar
        return;
    }
    strokeTo(sx, sy);
}

static void handleContact(int sx, int sy) {
    if (sy < BAR_H) { g_havePrev = false; return; }
    strokeTo(sx, sy);
}

static void handleLift() { g_havePrev = false; }

void setup() {
    Serial.begin(115200);
    delay(400);
    Serial.println("\n=== 04-touch-paint ===");

    tft.init();
    tft.setRotation(1);
    tft.fillScreen(TFT_BLACK);
    tft.setTextWrap(false);
    pinMode(27, OUTPUT);
    digitalWrite(27, HIGH);

    if (!touch.begin()) {
        Serial.println("!! touch init FAILED — continuing without it");
        tft.setTextColor(TFT_RED, TFT_BLACK);
        tft.setTextSize(2);
        tft.setCursor(10, 100);
        tft.print("touch init failed");
    } else {
        Serial.printf("touch OK, chipID=0x%02X\n", touch.chipId());
    }

    drawBar();
    clearCanvas();

    tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
    tft.setTextSize(1);
    tft.setCursor(4, SCREEN_H - 10);
    tft.print("tap a swatch; drag to paint; tap CLR to wipe");

    Serial.println("Ready. Tap a swatch; drag in the canvas to paint.");
}

void loop() {
    static uint32_t lastPoll = 0;
    if (millis() - lastPoll < 15) return;
    lastPoll = millis();

    auto s = touch.poll();
    if (!s.valid) {
        if (g_havePrev) handleLift();
        return;
    }

    int sx, sy;
    CST816::toLandscape(s.x, s.y, sx, sy);

    if (sx < 0 || sx >= SCREEN_W || sy < 0 || sy >= SCREEN_H) return;

    switch (s.event) {
        case CST816::PRESS:   handlePress(sx, sy);   break;
        case CST816::CONTACT: handleContact(sx, sy); break;
        case CST816::LIFT:    handleLift();          break;
        default: break;
    }
}
