// 03-touch-basics
//
// A minimum viable touch demo: draws a small cursor dot wherever your
// finger is on the screen, and shows the raw native and the translated
// landscape coordinates in a small readout at the top.
//
// Screen layout (landscape 320x240):
//   +----------------------------------------------------+
//   | ev: CONTACT   native: ( 95, 211)   screen: (211, 144)|
//   +----------------------------------------------------+
//   |                                                    |
//   |                  .  (cursor dot follows finger)    |
//   |                                                    |
//   +----------------------------------------------------+
//
// Serial prints an event line per change (PRESS / LIFT) so you can
// correlate what you're doing with what the chip reports.

#include <Arduino.h>
#include <TFT_eSPI.h>
#include "cst816.h"

static TFT_eSPI tft;
static CST816   touch;

static constexpr int SCREEN_W  = 320;
static constexpr int SCREEN_H  = 240;
static constexpr int HEADER_H  = 20;
static constexpr int CANVAS_Y  = HEADER_H + 2;
static constexpr int CANVAS_H  = SCREEN_H - CANVAS_Y;
static constexpr int CURSOR_R  = 6;

static int     g_lastDotX = -1, g_lastDotY = -1;
static CST816::Event g_lastEvent = CST816::NONE;

// --- drawing helpers ----------------------------------------------------

static void drawHeaderBackground() {
    tft.fillRect(0, 0, SCREEN_W, HEADER_H, TFT_NAVY);
    tft.drawFastHLine(0, HEADER_H, SCREEN_W, TFT_DARKGREY);
}

static void updateHeader(const CST816::Sample& s, int sx, int sy) {
    const char* ev = (s.event == CST816::PRESS)   ? "PRESS  "
                   : (s.event == CST816::CONTACT) ? "CONTACT"
                   : (s.event == CST816::LIFT)    ? "LIFT   " : "-      ";

    char line[80];
    snprintf(line, sizeof(line),
             "ev:%s  native:(%3u,%3u)  screen:(%3d,%3d)",
             ev, s.x, s.y, sx, sy);

    tft.setTextColor(TFT_WHITE, TFT_NAVY);
    tft.setTextSize(1);
    tft.setTextDatum(ML_DATUM);
    tft.setTextPadding(SCREEN_W - 6);
    tft.drawString(line, 4, HEADER_H / 2);
    tft.setTextPadding(0);
    tft.setTextDatum(TL_DATUM);
}

// Clamp a point so the cursor dot doesn't spill into the header row.
static bool inCanvas(int sx, int sy) {
    return sx >= 0 && sx < SCREEN_W && sy >= CANVAS_Y && sy < SCREEN_H;
}

static void drawCursor(int sx, int sy) {
    // Erase the previous position, draw the new one.
    if (g_lastDotX >= 0) {
        tft.fillCircle(g_lastDotX, g_lastDotY, CURSOR_R + 2, TFT_BLACK);
    }
    tft.fillCircle(sx, sy, CURSOR_R,     TFT_YELLOW);
    tft.drawCircle(sx, sy, CURSOR_R + 1, TFT_WHITE);
    g_lastDotX = sx;
    g_lastDotY = sy;
}

static void eraseCursor() {
    if (g_lastDotX >= 0) {
        tft.fillCircle(g_lastDotX, g_lastDotY, CURSOR_R + 2, TFT_BLACK);
        g_lastDotX = g_lastDotY = -1;
    }
}

// --- setup / loop -------------------------------------------------------

void setup() {
    Serial.begin(115200);
    delay(400);
    Serial.println("\n=== 03-touch-basics ===");

    // Display.
    tft.init();
    tft.setRotation(1);
    tft.fillScreen(TFT_BLACK);
    pinMode(27, OUTPUT);
    digitalWrite(27, HIGH);

    // Touch.
    if (!touch.begin()) {
        Serial.println("!! touch init FAILED");
        tft.setTextColor(TFT_RED, TFT_BLACK);
        tft.setTextSize(2);
        tft.setTextDatum(MC_DATUM);
        tft.drawString("touch init FAILED", SCREEN_W / 2, SCREEN_H / 2);
        while (true) delay(1000);
    }
    Serial.printf("touch OK, chipID=0x%02X (expect 0xB7 on CST816T)\n",
                  touch.chipId());

    drawHeaderBackground();

    // Initial "waiting" readout.
    CST816::Sample empty{};
    empty.event = CST816::NONE;
    updateHeader(empty, -1, -1);

    // Instructions in the canvas area.
    tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
    tft.setTextSize(2);
    tft.setTextDatum(MC_DATUM);
    tft.drawString("touch anywhere below", SCREEN_W / 2, SCREEN_H / 2 - 12);
    tft.setTextSize(1);
    tft.drawString("cursor follows finger; header shows coordinates",
                   SCREEN_W / 2, SCREEN_H / 2 + 12);
    tft.setTextDatum(TL_DATUM);
}

void loop() {
    static uint32_t lastPoll = 0;
    if (millis() - lastPoll < 15) return;
    lastPoll = millis();

    auto s = touch.poll();

    if (!s.valid) {
        // Synthetic lift if we were previously touching: erase the dot
        // and clear the header once so the display doesn't "stick" on
        // the last CONTACT values.
        if (g_lastEvent == CST816::PRESS || g_lastEvent == CST816::CONTACT) {
            eraseCursor();
            CST816::Sample empty{};
            empty.event = CST816::LIFT;
            updateHeader(empty, -1, -1);
            Serial.println("LIFT (synthetic: finger gone)");
            g_lastEvent = CST816::LIFT;
        }
        return;
    }

    int sx, sy;
    CST816::toLandscape(s.x, s.y, sx, sy);

    updateHeader(s, sx, sy);

    if (inCanvas(sx, sy)) {
        drawCursor(sx, sy);
    }

    // Serial: one line per event transition, chatty enough to observe
    // timing but not a flood.
    if (s.event != g_lastEvent) {
        const char* ev = (s.event == CST816::PRESS)   ? "PRESS"
                       : (s.event == CST816::CONTACT) ? "CONTACT"
                       : (s.event == CST816::LIFT)    ? "LIFT" : "?";
        Serial.printf("%-7s native=(%3u,%3u) screen=(%3d,%3d) gest=0x%02X\n",
                      ev, s.x, s.y, sx, sy, s.gesture);
        g_lastEvent = s.event;
    }
}
