// 07-ntp-clock
//
// A wall-clock for the JC2432W328C: connects to WiFi, syncs to an NTP
// pool, applies a POSIX timezone, and displays the result with big
// numerals on the screen.
//
// Screen layout (landscape 320x240):
//   +----------------------------------------------------+
//   |  CONNECTED · sync ok · -47 dBm                     |
//   +----------------------------------------------------+
//   |                                                    |
//   |               14:23:08                             |
//   |               Wed 2026-04-29                       |
//   |                                                    |
//   +----------------------------------------------------+
//   |  TZ: PST8PDT,M3.2.0,M11.1.0                        |
//   +----------------------------------------------------+

#include <Arduino.h>
#include <WiFi.h>
#include <time.h>
#include <TFT_eSPI.h>
#include "secrets.h"

static TFT_eSPI tft;

static constexpr int SCREEN_W = 320;
static constexpr int SCREEN_H = 240;

static constexpr int HEADER_H = 24;
static constexpr int FOOTER_Y = SCREEN_H - 22;
static constexpr int CLOCK_Y  = 96;
static constexpr int DATE_Y   = 160;

static constexpr uint32_t WIFI_TIMEOUT_MS = 20000;
static constexpr uint32_t SYNC_TIMEOUT_MS = 15000;
static constexpr uint32_t HEADER_REFRESH_MS = 4000;

// ---- rendering ---------------------------------------------------------

static void drawStaticChrome() {
    tft.fillScreen(TFT_BLACK);
    tft.fillRect(0, 0, SCREEN_W, HEADER_H, TFT_NAVY);
    tft.drawFastHLine(0, HEADER_H, SCREEN_W, TFT_DARKGREY);
    tft.drawFastHLine(0, FOOTER_Y - 4, SCREEN_W, TFT_DARKGREY);

    // Footer is static once drawn — TZ doesn't change while the sketch runs.
    tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
    tft.setTextSize(1);
    tft.setTextDatum(ML_DATUM);
    char tzLine[80]; snprintf(tzLine, sizeof tzLine, "TZ: %s", TIMEZONE);
    tft.drawString(tzLine, 6, FOOTER_Y + 8);
    tft.setTextDatum(TL_DATUM);
}

static void updateHeader(const char* state, uint16_t color) {
    tft.setTextColor(color, TFT_NAVY);
    tft.setTextSize(2);
    tft.setTextDatum(ML_DATUM);
    tft.setTextPadding(SCREEN_W - 12);
    tft.drawString(state, 6, HEADER_H / 2);
    tft.setTextPadding(0);
    tft.setTextDatum(TL_DATUM);
}

static void drawClock(const char* hms) {
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setTextSize(7);
    tft.setTextDatum(MC_DATUM);
    tft.setTextPadding(SCREEN_W - 20);
    tft.drawString(hms, SCREEN_W / 2, CLOCK_Y);
    tft.setTextPadding(0);
    tft.setTextDatum(TL_DATUM);
}

static void drawDate(const char* dateLine) {
    tft.setTextColor(TFT_CYAN, TFT_BLACK);
    tft.setTextSize(2);
    tft.setTextDatum(MC_DATUM);
    tft.setTextPadding(SCREEN_W - 20);
    tft.drawString(dateLine, SCREEN_W / 2, DATE_Y);
    tft.setTextPadding(0);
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

// ---- time --------------------------------------------------------------

// configTime sets up SNTP on its own background task. It returns
// immediately; the system time slowly converges to the NTP truth as
// packets come back. We treat anything past year 2024 as "synced".
static bool waitForTimeSync() {
    configTzTime(TIMEZONE, NTP_SERVER_1, NTP_SERVER_2, NTP_SERVER_3);
    Serial.println("NTP: configTzTime issued; waiting for first sync");
    uint32_t start = millis();
    while (millis() - start < SYNC_TIMEOUT_MS) {
        time_t now;
        time(&now);
        if (now > 1735689600 /* 2025-01-01 UTC */) {
            return true;
        }
        delay(100);
    }
    return false;
}

// ---- main loop helpers --------------------------------------------------

static const char* WEEKDAY[] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };

static void formatNow(char* hms, size_t hmsSize, char* date, size_t dateSize) {
    time_t now;
    time(&now);
    struct tm tm;
    localtime_r(&now, &tm);
    snprintf(hms, hmsSize, "%02d:%02d:%02d",
             tm.tm_hour, tm.tm_min, tm.tm_sec);
    snprintf(date, dateSize, "%s %04d-%02d-%02d",
             WEEKDAY[tm.tm_wday], tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
}

static void refreshHeader() {
    char line[64];
    if (WiFi.status() == WL_CONNECTED) {
        snprintf(line, sizeof line, "CONNECTED  *  sync ok  *  %d dBm", WiFi.RSSI());
        updateHeader(line, TFT_GREEN);
    } else {
        updateHeader("DISCONNECTED  *  reconnecting...", TFT_RED);
    }
}

void setup() {
    Serial.begin(115200);
    delay(400);
    Serial.println("\n=== 07-ntp-clock ===");

    tft.init();
    tft.setRotation(1);
    pinMode(27, OUTPUT);
    digitalWrite(27, HIGH);
    drawStaticChrome();

    updateHeader("CONNECTING to WiFi...", TFT_YELLOW);
    drawClock("--:--:--");
    drawDate("waiting for network");

    if (!connectWiFi()) {
        updateHeader("WIFI FAILED  *  rebooting in 5s", TFT_RED);
        Serial.println("WiFi failed; restarting in 5s");
        delay(5000);
        ESP.restart();
    }

    updateHeader("CONNECTED  *  syncing time...", TFT_YELLOW);
    drawDate("contacting NTP server");

    if (!waitForTimeSync()) {
        updateHeader("NTP FAILED  *  rebooting in 5s", TFT_RED);
        Serial.println("NTP sync timed out; restarting in 5s");
        delay(5000);
        ESP.restart();
    }
    Serial.println("NTP: synced");
}

void loop() {
    static char lastHms[16]  = "";
    static char lastDate[24] = "";
    static uint32_t lastHeader = 0;

    char hms[16];
    char date[24];
    formatNow(hms, sizeof hms, date, sizeof date);

    // Only redraw fields that changed: clock once per second, date
    // once per day. Cheap on SPI traffic, no flicker.
    if (strcmp(hms, lastHms) != 0) {
        drawClock(hms);
        strcpy(lastHms, hms);
    }
    if (strcmp(date, lastDate) != 0) {
        drawDate(date);
        strcpy(lastDate, date);
    }

    if (millis() - lastHeader >= HEADER_REFRESH_MS) {
        lastHeader = millis();
        refreshHeader();
    }

    delay(100);  // we redraw at ~10 Hz max; the clock display only changes once per second
}
