// 01-display-basics
//
// A one-file tour of the JC2432W328C display. Cycles through five phases,
// each dwelling a few seconds so a reader can study both the screen and
// the code that produced it:
//
//   phase 0 — the "black fill" trick (what the panel shows before/after)
//   phase 1 — rotations 0..3 (portrait, landscape, portrait-flipped, landscape-flipped)
//   phase 2 — primary colors + an RGB565 encoding demo
//   phase 3 — shapes (line, rect, fillRect, circle, fillCircle, triangle)
//   phase 4 — text (sizes, datums, colors)
//
// On the last phase, the screen settles on a "ready" message and the sketch
// loops back to phase 1, so you can rewatch the tour without resetting.

#include <Arduino.h>
#include <TFT_eSPI.h>

static TFT_eSPI tft;

// Landscape dimensions once setRotation(1) is in effect.
static constexpr int SCREEN_W = 320;
static constexpr int SCREEN_H = 240;

// -- helpers -------------------------------------------------------------

// Center a short banner across the top of the landscape screen.
static void banner(const char* title, uint16_t fg, uint16_t bg) {
    tft.setRotation(1);
    tft.fillRect(0, 0, SCREEN_W, 22, bg);
    tft.setTextColor(fg, bg);
    tft.setTextDatum(MC_DATUM);
    tft.setTextSize(2);
    tft.drawString(title, SCREEN_W / 2, 11);
    tft.setTextDatum(TL_DATUM);
}

// -- phases --------------------------------------------------------------

// Phase 0: show what init() leaves behind, then fix it with fillScreen.
// Runs once at setup. A reader who resets the board can see the garbage
// pattern the panel holds before the first fillScreen.
static void phase0_blackFill() {
    // The fillScreen is intentionally delayed so the "garbage" shows up
    // for ~1.5 s on a fresh boot. In your own code, call fillScreen
    // immediately after init() to avoid this flash.
    delay(1500);
    tft.fillScreen(TFT_BLACK);
    delay(400);
}

static void phase1_rotations() {
    const char* labels[4] = {
        "rotation 0 (portrait 240x320)",
        "rotation 1 (landscape 320x240)",
        "rotation 2 (portrait flipped)",
        "rotation 3 (landscape flipped)",
    };
    const uint16_t bgs[4] = { TFT_NAVY, TFT_DARKGREEN, TFT_MAROON, TFT_PURPLE };

    for (int r = 0; r < 4; r++) {
        tft.setRotation(r);
        tft.fillScreen(bgs[r]);
        tft.setTextColor(TFT_WHITE, bgs[r]);
        tft.setTextDatum(MC_DATUM);
        tft.setTextSize(1);
        tft.drawString(labels[r], tft.width() / 2, tft.height() / 2);
        // Small arrow pointing "up" in the current orientation, so the
        // reader can see where the top of the panel is for each rotation.
        int cx = tft.width() / 2, cy = tft.height() / 2 - 40;
        tft.fillTriangle(cx, cy - 14, cx - 10, cy + 4, cx + 10, cy + 4, TFT_WHITE);
        tft.setTextDatum(TL_DATUM);
        delay(1500);
    }
    tft.setRotation(1);
}

// RGB565 helper: 5 red bits, 6 green bits, 5 blue bits, packed MSB-first.
// Equivalent to tft.color565(r, g, b).
static constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

static void phase2_colors() {
    tft.fillScreen(TFT_BLACK);
    banner("colors + RGB565", TFT_WHITE, TFT_BLACK);

    // Row of named primaries.
    struct Swatch { const char* name; uint16_t color; };
    const Swatch named[] = {
        { "RED",     TFT_RED     },
        { "GREEN",   TFT_GREEN   },
        { "BLUE",    TFT_BLUE    },
        { "YELLOW",  TFT_YELLOW  },
        { "CYAN",    TFT_CYAN    },
        { "MAGENTA", TFT_MAGENTA },
        { "WHITE",   TFT_WHITE   },
    };
    const int n = sizeof(named) / sizeof(named[0]);
    const int sw = SCREEN_W / n;
    for (int i = 0; i < n; i++) {
        tft.fillRect(i * sw, 30, sw, 40, named[i].color);
        tft.setTextColor(TFT_BLACK, named[i].color);
        tft.setTextSize(1);
        tft.setTextDatum(MC_DATUM);
        tft.drawString(named[i].name, i * sw + sw / 2, 30 + 40 / 2);
    }
    tft.setTextDatum(TL_DATUM);

    // Horizontal gradient computed from rgb565(): show the encoding works.
    for (int x = 0; x < SCREEN_W; x++) {
        uint8_t red   = map(x, 0, SCREEN_W - 1, 0, 255);
        uint8_t green = map(x, 0, SCREEN_W - 1, 255, 0);
        tft.drawFastVLine(x, 90, 40, rgb565(red, green, 64));
    }
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.drawString("rgb565(R_fade, G_fade, 64) gradient", 4, 135);

    // A brightness ramp: eight evenly spaced grays.
    for (int i = 0; i < 8; i++) {
        uint8_t v = (i * 255) / 7;
        tft.fillRect(i * (SCREEN_W / 8), 155, SCREEN_W / 8, 40, rgb565(v, v, v));
    }
    tft.drawString("8-step grayscale (rgb565(v, v, v))", 4, 200);

    delay(4000);
}

static void phase3_shapes() {
    tft.fillScreen(TFT_BLACK);
    banner("shapes", TFT_WHITE, TFT_BLACK);

    // Lines.
    tft.drawLine(10, 40, 150, 80, TFT_YELLOW);
    tft.drawLine(150, 40, 10, 80, TFT_YELLOW);

    // Rectangles: outlined vs. filled.
    tft.drawRect(170, 40, 60, 40, TFT_CYAN);
    tft.fillRect(240, 40, 60, 40, TFT_CYAN);

    // Circles.
    tft.drawCircle(40, 140, 25, TFT_RED);
    tft.fillCircle(110, 140, 25, TFT_RED);

    // Triangles.
    tft.drawTriangle(180, 165, 230, 115, 280, 165, TFT_GREEN);
    tft.fillTriangle(200, 220, 230, 170, 260, 220, TFT_GREEN);

    // Labels below each pair.
    tft.setTextSize(1);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.drawString("line", 60, 92);
    tft.drawString("rect / fillRect", 180, 92);
    tft.drawString("circle / fillCircle", 30, 172);
    tft.drawString("triangle / fillTriangle", 185, 228);

    delay(4000);
}

static void phase4_text() {
    tft.fillScreen(TFT_BLACK);
    banner("text", TFT_WHITE, TFT_BLACK);

    // Sizes 1..4 of the built-in GLCD font (each "size" is an integer
    // scale of the 6x8 glyph — size 2 = 12x16, size 3 = 18x24, size 4 = 24x32).
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    for (int s = 1; s <= 4; s++) {
        tft.setTextSize(s);
        tft.setCursor(4, 30 + (s - 1) * 28);
        tft.printf("size %d: HelloCYD", s);
    }

    // Datums: TL vs. MC vs. BR. Same string, three reference points.
    int y = 180;
    tft.setTextSize(1);
    tft.setTextColor(TFT_YELLOW, TFT_BLACK);

    tft.setTextDatum(TL_DATUM);
    tft.drawString("[TL]", 4, y);
    tft.fillCircle(4, y, 2, TFT_RED);

    tft.setTextDatum(MC_DATUM);
    tft.drawString("[MC]", SCREEN_W / 2, y + 10);
    tft.fillCircle(SCREEN_W / 2, y + 10, 2, TFT_RED);

    tft.setTextDatum(BR_DATUM);
    tft.drawString("[BR]", SCREEN_W - 4, y + 20);
    tft.fillCircle(SCREEN_W - 4, y + 20, 2, TFT_RED);

    // Reset to TL so nothing else in the sketch is surprised.
    tft.setTextDatum(TL_DATUM);

    // Short note on the datum demo, outside the three anchor lines.
    tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
    tft.drawString("red dot = the anchor point setTextDatum() uses", 4, 220);

    delay(4500);
}

// -- setup / loop --------------------------------------------------------

void setup() {
    Serial.begin(115200);
    delay(400);
    Serial.println("\n=== 01-display-basics ===");

    tft.init();
    tft.setRotation(1);

    // (Intentionally *not* fillScreen'ing here — phase 0 shows you why you
    // normally would. Phase 0 does it 1.5 seconds later.)
    pinMode(27, OUTPUT);
    digitalWrite(27, HIGH);  // backlight on, independent of TFT_BL init

    phase0_blackFill();
}

void loop() {
    phase1_rotations();
    phase2_colors();
    phase3_shapes();
    phase4_text();

    // Final rest state before looping back.
    tft.fillScreen(TFT_BLACK);
    banner("ready", TFT_GREEN, TFT_BLACK);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setTextSize(1);
    tft.drawString("looping in 2s...", 4, SCREEN_H - 12);
    delay(2000);
}
