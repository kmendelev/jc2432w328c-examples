// 02-backlight-dim
//
// The JC2432W328C's backlight is not magic — it's a regular GPIO (27)
// with an LED driver on the other side of the board. This example
// replaces the usual digitalWrite(27, HIGH) with an 8-bit PWM so you
// can set any brightness from 0 (off) to 255 (full).
//
// Uses the ESP32 "ledc" peripheral. One channel, one timer, one pin.
//
// Layout (landscape):
//   +----------------------------------------------------+
//   |                                                    |
//   |          LEVEL: 123 / 255   (58%)                  |
//   |                                                    |
//   |          [=============               ]            |   <- progress bar
//   |                                                    |
//   |        freq: 5000 Hz   8-bit                       |
//   +----------------------------------------------------+

#include <Arduino.h>
#include <TFT_eSPI.h>

static TFT_eSPI tft;

// Backlight config.
static constexpr int BL_PIN        = 27;
static constexpr int BL_CHANNEL    = 0;       // ledc channel 0..15
static constexpr int BL_FREQ_HZ    = 5000;    // high enough to be flicker-free
static constexpr int BL_RESOLUTION = 8;       // 8 bits → duty range 0..255
static constexpr int BL_MAX        = (1 << BL_RESOLUTION) - 1;

// Screen layout (landscape 320x240).
static constexpr int SCREEN_W = 320;
static constexpr int SCREEN_H = 240;
static constexpr int BAR_X    = 30;
static constexpr int BAR_Y    = 130;
static constexpr int BAR_W    = SCREEN_W - 2 * BAR_X;
static constexpr int BAR_H    = 22;

static void setBacklight(uint8_t level) {
    ledcWrite(BL_CHANNEL, level);
}

static void drawStatic() {
    tft.fillScreen(TFT_BLACK);

    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setTextDatum(MC_DATUM);

    tft.setTextSize(2);
    tft.drawString("backlight PWM", SCREEN_W / 2, 30);

    tft.setTextSize(1);
    tft.drawString("ledc channel 0, 5000 Hz, 8-bit resolution", SCREEN_W / 2, 60);
    tft.drawString("GPIO 27", SCREEN_W / 2, 74);

    // Progress-bar frame.
    tft.drawRect(BAR_X - 2, BAR_Y - 2, BAR_W + 4, BAR_H + 4, TFT_DARKGREY);

    tft.setTextDatum(TL_DATUM);
}

static void drawLevel(uint16_t level) {
    // Only redraw the numeric readout when the displayed digits actually
    // change — otherwise we'd repaint identical text every 8 ms and a
    // reader would see flicker even though the glyphs are "stable".
    static int last_level = -1;
    static int last_pct   = -1;
    int pct = (level * 100 + BL_MAX / 2) / BL_MAX;

    if ((int)level != last_level || pct != last_pct) {
        // setTextPadding tells drawString to fill out to a fixed pixel
        // width with the background color, so each write erases the
        // previous glyphs atomically — no fillRect-then-drawString gap.
        char line[48];
        snprintf(line, sizeof(line), "%3u / %3u   %3d%%", level, BL_MAX, pct);
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.setTextSize(3);
        tft.setTextDatum(MC_DATUM);
        tft.setTextPadding(SCREEN_W - 20);
        tft.drawString(line, SCREEN_W / 2, 106);
        tft.setTextPadding(0);
        tft.setTextDatum(TL_DATUM);
        last_level = (int)level;
        last_pct   = pct;
    }

    // Progress bar fill.
    int filled = (int)level * BAR_W / BL_MAX;
    // Gradient the bar from dim yellow → bright green as level rises,
    // for no other reason than it looks good and reinforces "brighter".
    uint16_t color = tft.color565(
        map(level, 0, BL_MAX, 80, 20),   // R fades down
        map(level, 0, BL_MAX, 80, 255),  // G rises
        0);
    tft.fillRect(BAR_X, BAR_Y, filled, BAR_H, color);
    tft.fillRect(BAR_X + filled, BAR_Y, BAR_W - filled, BAR_H, TFT_BLACK);
}

void setup() {
    Serial.begin(115200);
    delay(400);
    Serial.println("\n=== 02-backlight-dim ===");

    // Bring up the display first; its driver uses the pins we care about
    // *except* GPIO 27. (We explicitly omitted -D TFT_BL in platformio.ini
    // so TFT_eSPI leaves 27 alone.)
    tft.init();
    tft.setRotation(1);
    tft.fillScreen(TFT_BLACK);

    // Set up the ledc peripheral on GPIO 27.
    //
    //   ledcSetup   — picks the PWM frequency and bit resolution for a channel.
    //   ledcAttachPin — routes that channel's output to a physical pin.
    //
    // On Arduino-ESP32 3.x these two merge into a single ledcAttach(pin, freq, res).
    // We use the 2.x names here because espressif32 @ 6.x (what this project
    // pins) ships Arduino-ESP32 2.x.
    ledcSetup(BL_CHANNEL, BL_FREQ_HZ, BL_RESOLUTION);
    ledcAttachPin(BL_PIN, BL_CHANNEL);

    // Start at full brightness so we can see the screen before the sweep
    // kicks in.
    setBacklight(BL_MAX);
    drawStatic();

    Serial.printf("ledc on GPIO %d, channel %d, freq %d Hz, %d-bit duty\n",
                  BL_PIN, BL_CHANNEL, BL_FREQ_HZ, BL_RESOLUTION);
    Serial.println("sweeping backlight...");
}

void loop() {
    // Triangle wave: full → off → full, taking ~4 s round trip.
    // At 8 bits × 2 directions × 8 ms step = ~4 seconds.
    constexpr int STEP_DELAY_MS = 8;

    for (int lvl = BL_MAX; lvl >= 0; lvl--) {
        setBacklight((uint8_t)lvl);
        drawLevel(lvl);
        delay(STEP_DELAY_MS);
    }
    for (int lvl = 0; lvl <= BL_MAX; lvl++) {
        setBacklight((uint8_t)lvl);
        drawLevel(lvl);
        delay(STEP_DELAY_MS);
    }
}
