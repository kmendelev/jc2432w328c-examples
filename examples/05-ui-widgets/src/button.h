// button.h — a minimal tappable-button widget for TFT_eSPI + CST816.
//
// Copy this file into any example that needs simple tap-to-action UI;
// it's deliberately tiny (under 80 lines) so you can read it in full.
//
// Usage:
//   Button btn{.x=40, .y=60, .w=80, .h=36, .label="OK"};
//   btn.draw(tft);
//   ...
//   if (btn.hit(sx, sy) && event == CST816::PRESS) { ... action ... }
//
// The button has no internal state. It's a styled rectangle with a
// label and a hit-test. Any "pressed" / "toggled" appearance is the
// caller's job to manage, which keeps the class free of UI semantics
// (momentary? toggle? latched?) that vary by app.

#pragma once

#include <Arduino.h>
#include <TFT_eSPI.h>

struct ButtonStyle {
    uint16_t fill        = TFT_DARKGREY;
    uint16_t fillActive  = TFT_BLUE;     // used when draw(tft, /*active=*/true)
    uint16_t border      = TFT_BLACK;
    uint16_t borderActive= TFT_WHITE;
    uint16_t text        = TFT_WHITE;
    uint8_t  textSize    = 2;
};

// Note: `style` has no default member initializer because that would
// disqualify Button as a C++11 aggregate. Pass `{}` explicitly in
// aggregate init if you want the defaults, or assign to `btn.style`
// after construction.
struct Button {
    int16_t  x, y, w, h;
    const char* label;
    ButtonStyle style;

    // Hit-test using screen coordinates (already in landscape frame).
    bool hit(int sx, int sy) const {
        return sx >= x && sx < x + w && sy >= y && sy < y + h;
    }

    // Render. Call with active=true when you want the pressed / selected
    // visual — the caller decides what that means semantically.
    void draw(TFT_eSPI& tft, bool active = false) const {
        uint16_t fill   = active ? style.fillActive   : style.fill;
        uint16_t border = active ? style.borderActive : style.border;
        tft.fillRect(x, y, w, h, fill);
        tft.drawRect(x, y, w, h, border);
        if (active) tft.drawRect(x + 1, y + 1, w - 2, h - 2, border);

        if (label) {
            tft.setTextColor(style.text, fill);
            tft.setTextSize(style.textSize);
            tft.setTextDatum(MC_DATUM);
            tft.setTextPadding(0);
            tft.drawString(label, x + w / 2, y + h / 2);
            tft.setTextDatum(TL_DATUM);
        }
    }
};
