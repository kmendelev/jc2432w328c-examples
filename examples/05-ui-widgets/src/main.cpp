// 05-ui-widgets
//
// A small counter app built from reusable Button widgets. Demonstrates:
//   - Hit-testing a row of buttons with a minimal widget class.
//   - Distinguishing momentary (action-on-press) vs. toggle (state-
//     on-press) button semantics — both using the same widget.
//   - A press-highlight animation: button redraws as "active" on PRESS
//     and back to idle on LIFT, so you see your tap register.
//
// Screen layout (landscape 320x240):
//   +----------------------------------------------------+
//   | counter:  42                                        |
//   |                                                    |
//   |   [ - ]   [ + ]   [ Reset ]   [ Color ]            |
//   |                                                    |
//   | color: red                                          |
//   +----------------------------------------------------+

#include <Arduino.h>
#include <TFT_eSPI.h>
#include "cst816.h"
#include "button.h"

static TFT_eSPI tft;
static CST816   touch;

static constexpr int SCREEN_W = 320;
static constexpr int SCREEN_H = 240;

// --- counter state ------------------------------------------------------

static int g_counter = 0;

struct ColorChoice { const char* name; uint16_t color; };
static const ColorChoice COLORS[] = {
    { "red",    TFT_RED    },
    { "green",  TFT_GREEN  },
    { "blue",   TFT_BLUE   },
    { "yellow", TFT_YELLOW },
    { "cyan",   TFT_CYAN   },
    { "white",  TFT_WHITE  },
};
static constexpr int N_COLORS = sizeof(COLORS) / sizeof(COLORS[0]);
static int g_colorIdx = 0;

// --- buttons ------------------------------------------------------------

// Row of four buttons, centered vertically. Button widths are chosen so
// they fit comfortably with a ~16 px gutter.
static constexpr int ROW_Y   = 110;
static constexpr int BTN_H   = 50;
static constexpr int BTN_W_SMALL = 50;
static constexpr int BTN_W_MED   = 80;
static constexpr int GUTTER = 14;

// Compute x positions left to right, starting at x0.
static constexpr int X0 = 16;
static constexpr int X_MINUS = X0;
static constexpr int X_PLUS  = X_MINUS + BTN_W_SMALL + GUTTER;
static constexpr int X_RESET = X_PLUS  + BTN_W_SMALL + GUTTER;
static constexpr int X_COLOR = X_RESET + BTN_W_MED   + GUTTER;

static Button btnMinus { X_MINUS, ROW_Y, BTN_W_SMALL, BTN_H, "-",     {} };
static Button btnPlus  { X_PLUS,  ROW_Y, BTN_W_SMALL, BTN_H, "+",     {} };
static Button btnReset { X_RESET, ROW_Y, BTN_W_MED,   BTN_H, "Reset", {} };
static Button btnColor { X_COLOR, ROW_Y, BTN_W_MED,   BTN_H, "Color", {} };

static Button* const ALL_BUTTONS[] = { &btnMinus, &btnPlus, &btnReset, &btnColor };
static constexpr int N_BUTTONS = sizeof(ALL_BUTTONS) / sizeof(ALL_BUTTONS[0]);

// --- rendering ----------------------------------------------------------

static void drawCounter() {
    // Large numeric display, flicker-free via setTextPadding.
    tft.setTextSize(4);
    tft.setTextColor(COLORS[g_colorIdx].color, TFT_BLACK);
    tft.setTextDatum(ML_DATUM);
    tft.setTextPadding(SCREEN_W - 180);
    char s[12]; snprintf(s, sizeof s, "%d", g_counter);
    tft.drawString(s, 180, 40);
    tft.setTextPadding(0);
    tft.setTextDatum(TL_DATUM);
}

static void drawCounterLabel() {
    tft.setTextSize(2);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setCursor(16, 28);
    tft.print("counter:");
}

static void drawColorLabel() {
    tft.setTextSize(2);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setTextDatum(ML_DATUM);
    tft.setTextPadding(SCREEN_W - 20);
    char s[32]; snprintf(s, sizeof s, "color: %s", COLORS[g_colorIdx].name);
    tft.drawString(s, 16, SCREEN_H - 22);
    tft.setTextPadding(0);
    tft.setTextDatum(TL_DATUM);
}

static void drawAll() {
    tft.fillScreen(TFT_BLACK);
    drawCounterLabel();
    drawCounter();
    for (int i = 0; i < N_BUTTONS; i++) ALL_BUTTONS[i]->draw(tft, false);
    drawColorLabel();
}

// --- actions ------------------------------------------------------------

static void onMinus() { g_counter--; drawCounter(); }
static void onPlus()  { g_counter++; drawCounter(); }
static void onReset() { g_counter = 0; drawCounter(); }
static void onColor() { g_colorIdx = (g_colorIdx + 1) % N_COLORS; drawCounter(); drawColorLabel(); }

// --- main loop ----------------------------------------------------------

static Button* g_pressedBtn = nullptr;   // currently-held button, if any

static void handlePress(int sx, int sy) {
    // Debounce: the CST816 occasionally re-asserts PRESS during a single
    // contact (it briefly reports "no finger" for one sample, then a fresh
    // PRESS on the next). Without this guard, one tap fires the action
    // multiple times.
    if (g_pressedBtn) return;
    for (int i = 0; i < N_BUTTONS; i++) {
        Button* b = ALL_BUTTONS[i];
        if (b->hit(sx, sy)) {
            g_pressedBtn = b;
            b->draw(tft, true);                         // show pressed state
            if      (b == &btnMinus) onMinus();
            else if (b == &btnPlus)  onPlus();
            else if (b == &btnReset) onReset();
            else if (b == &btnColor) onColor();
            return;
        }
    }
}

static void handleLift() {
    if (g_pressedBtn) {
        g_pressedBtn->draw(tft, false);                 // release highlight
        g_pressedBtn = nullptr;
    }
}

void setup() {
    Serial.begin(115200);
    delay(400);
    Serial.println("\n=== 05-ui-widgets ===");

    tft.init();
    tft.setRotation(1);
    tft.fillScreen(TFT_BLACK);
    pinMode(27, OUTPUT);
    digitalWrite(27, HIGH);

    if (!touch.begin()) {
        Serial.println("!! touch init FAILED");
        tft.setTextColor(TFT_RED, TFT_BLACK);
        tft.setTextSize(2);
        tft.setCursor(10, SCREEN_H / 2);
        tft.print("touch init failed");
        while (true) delay(1000);
    }
    Serial.printf("touch OK, chipID=0x%02X\n", touch.chipId());

    drawAll();
}

void loop() {
    static uint32_t lastPoll = 0;
    if (millis() - lastPoll < 15) return;
    lastPoll = millis();

    auto s = touch.poll();
    if (!s.valid) {
        if (g_pressedBtn) handleLift();   // finger gone
        return;
    }

    int sx, sy;
    CST816::toLandscape(s.x, s.y, sx, sy);

    switch (s.event) {
        case CST816::PRESS:   handlePress(sx, sy); break;
        case CST816::LIFT:    handleLift();        break;
        // CONTACT intentionally ignored: we want "press to fire" semantics,
        // not "hold to repeat". See customization section of the README for
        // how to add auto-repeat.
        default: break;
    }
}
