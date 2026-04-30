// 08-http-text
//
// Fetch JSON from Open-Meteo (https://open-meteo.com/), parse it
// with ArduinoJson, render a small weather dashboard.
//
// Three new ideas on top of 07:
//   1. HTTPS GET with WiFiClientSecure + HTTPClient.
//   2. JSON parsing on a microcontroller with ArduinoJson v7.
//   3. Mapping a fixed enum (WMO weather code) to a human label.
//
// Layout (landscape 320x240):
//   +----------------------------------------------------+
//   |  WEATHER  *  San Francisco  *  -47 dBm             |
//   +----------------------------------------------------+
//   |                                                    |
//   |       17.5°C       Partly cloudy                   |
//   |                                                    |
//   |       Humidity: 62%      Wind: 12.3 km/h           |
//   |                                                    |
//   +----------------------------------------------------+
//   |  updated 14:23  *  next refresh in 04:23           |
//   +----------------------------------------------------+

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <TFT_eSPI.h>
#include "secrets.h"

static TFT_eSPI tft;

static constexpr int SCREEN_W = 320;
static constexpr int SCREEN_H = 240;

static constexpr int HEADER_H = 24;
static constexpr int FOOTER_Y = SCREEN_H - 22;

static constexpr int TEMP_Y    = 80;
static constexpr int COND_Y    = 80;
static constexpr int DETAIL_Y  = 150;

static constexpr uint32_t WIFI_TIMEOUT_MS  = 20000;
static constexpr uint32_t REFRESH_MS       = 5UL * 60UL * 1000UL;  // 5 minutes
static constexpr uint32_t RETRY_MS         = 15UL * 1000UL;        // backoff on failure
static constexpr uint32_t HTTP_TIMEOUT_MS  = 10000;
static constexpr uint32_t FOOTER_TICK_MS   = 1000;

// ---- weather code -> short label ---------------------------------------
//
// WMO 4677 standard codes, condensed to what Open-Meteo returns. Full
// list at https://open-meteo.com/en/docs (search for "WMO Weather
// interpretation codes").
static const char* labelFor(int code) {
    switch (code) {
        case 0:  return "Clear";
        case 1:  return "Mainly clear";
        case 2:  return "Partly cloudy";
        case 3:  return "Overcast";
        case 45: case 48: return "Fog";
        case 51: case 53: case 55: return "Drizzle";
        case 56: case 57: return "Frz drizzle";
        case 61: case 63: case 65: return "Rain";
        case 66: case 67: return "Frz rain";
        case 71: case 73: case 75: return "Snow";
        case 77: return "Snow grains";
        case 80: case 81: case 82: return "Showers";
        case 85: case 86: return "Snow shwrs";
        case 95: return "Thunderstorm";
        case 96: case 99: return "T-storm/hail";
        default: return "Unknown";
    }
}

// ---- decoded reading we care about -------------------------------------

struct Reading {
    bool   valid       = false;
    float  tempC       = NAN;
    int    humidity    = -1;
    float  windKmh     = NAN;
    int    weatherCode = -1;
    char   timeLocal[8] = "--:--";   // "HH:MM" extracted from API response
};

static Reading g_last;
static uint32_t g_lastFetchMs = 0;
static bool g_haveOne = false;

// ---- rendering ---------------------------------------------------------

static void drawStaticChrome() {
    tft.fillScreen(TFT_BLACK);
    tft.fillRect(0, 0, SCREEN_W, HEADER_H, TFT_NAVY);
    tft.drawFastHLine(0, HEADER_H, SCREEN_W, TFT_DARKGREY);
    tft.drawFastHLine(0, FOOTER_Y - 4, SCREEN_W, TFT_DARKGREY);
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

static void drawTemperature(float c) {
    char line[16];
    if (isnan(c)) {
        snprintf(line, sizeof line, "--.-C");
    } else {
        snprintf(line, sizeof line, "%.1fC", c);
    }
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setTextSize(4);
    tft.setTextDatum(ML_DATUM);
    tft.setTextPadding(150);
    tft.drawString(line, 16, TEMP_Y);
    tft.setTextPadding(0);
    tft.setTextDatum(TL_DATUM);
}

static void drawCondition(const char* label) {
    tft.setTextColor(TFT_CYAN, TFT_BLACK);
    tft.setTextSize(2);
    tft.setTextDatum(ML_DATUM);
    tft.setTextPadding(SCREEN_W - 170);
    tft.drawString(label, 170, COND_Y);
    tft.setTextPadding(0);
    tft.setTextDatum(TL_DATUM);
}

static void drawDetails(int humidity, float windKmh) {
    char line[48];
    if (humidity < 0 || isnan(windKmh)) {
        snprintf(line, sizeof line, "Humidity: --   Wind: --");
    } else {
        snprintf(line, sizeof line, "Humidity: %d%%   Wind: %.1f km/h",
                 humidity, windKmh);
    }
    tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    tft.setTextSize(2);
    tft.setTextDatum(ML_DATUM);
    tft.setTextPadding(SCREEN_W - 20);
    tft.drawString(line, 16, DETAIL_Y);
    tft.setTextPadding(0);
    tft.setTextDatum(TL_DATUM);
}

static void drawFooter(const char* updated, uint32_t msToNext) {
    char line[64];
    int totalSec = (int)(msToNext / 1000);
    int mm = totalSec / 60;
    int ss = totalSec % 60;
    snprintf(line, sizeof line, "updated %s  *  next in %02d:%02d",
             updated, mm, ss);

    tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
    tft.setTextSize(1);
    tft.setTextDatum(ML_DATUM);
    tft.setTextPadding(SCREEN_W - 12);
    tft.drawString(line, 6, FOOTER_Y + 8);
    tft.setTextPadding(0);
    tft.setTextDatum(TL_DATUM);
}

static void redrawReading(const Reading& r) {
    drawTemperature(r.tempC);
    drawCondition(r.valid ? labelFor(r.weatherCode) : "no data");
    drawDetails(r.humidity, r.windKmh);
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

// ---- HTTPS fetch + JSON parse ------------------------------------------
//
// Open-Meteo response (truncated):
//   {
//     "current": {
//       "time": "2026-04-29T14:00",
//       "temperature_2m": 17.5,
//       "relative_humidity_2m": 62,
//       "weather_code": 3,
//       "wind_speed_10m": 12.3
//     }
//   }
//
// We don't pin a CA bundle here — setInsecure() skips cert validation.
// For a public read-only weather endpoint that's a reasonable
// trade-off; a production app should ship a root cert and verify.
static bool fetchWeather(Reading& out) {
    char url[256];
    snprintf(url, sizeof url,
             "https://api.open-meteo.com/v1/forecast"
             "?latitude=%s&longitude=%s"
             "&current=temperature_2m,relative_humidity_2m,"
             "weather_code,wind_speed_10m"
             "&timezone=auto",
             WEATHER_LAT, WEATHER_LON);
    Serial.printf("GET %s\n", url);

    WiFiClientSecure client;
    client.setInsecure();
    client.setTimeout(HTTP_TIMEOUT_MS / 1000);

    HTTPClient http;
    http.setTimeout(HTTP_TIMEOUT_MS);
    if (!http.begin(client, url)) {
        Serial.println("http.begin failed");
        return false;
    }

    int status = http.GET();
    Serial.printf("HTTP %d\n", status);
    if (status != HTTP_CODE_OK) {
        http.end();
        return false;
    }

    // Open-Meteo serves with Transfer-Encoding: chunked. getString()
    // decodes the chunk framing for us; getStream() would hand the
    // raw hex-prefixed chunks straight to ArduinoJson and the parser
    // would choke on the leading length line. Body is ~400 bytes —
    // a String is fine.
    String body = http.getString();
    http.end();

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, body);

    if (err) {
        Serial.printf("JSON parse failed: %s\n", err.c_str());
        return false;
    }

    JsonObject cur = doc["current"];
    if (cur.isNull()) {
        Serial.println("no 'current' object in response");
        return false;
    }

    out.valid       = true;
    out.tempC       = cur["temperature_2m"]      | NAN;
    out.humidity    = cur["relative_humidity_2m"]| -1;
    out.windKmh     = cur["wind_speed_10m"]      | NAN;
    out.weatherCode = cur["weather_code"]        | -1;

    // Time arrives as "YYYY-MM-DDTHH:MM" — pull out the HH:MM tail.
    const char* t = cur["time"] | "";
    size_t len = strlen(t);
    if (len >= 5) {
        memcpy(out.timeLocal, t + len - 5, 5);
        out.timeLocal[5] = '\0';
    } else {
        strcpy(out.timeLocal, "--:--");
    }

    Serial.printf("parsed: %.1fC %d%% %.1fkm/h code=%d at %s\n",
                  out.tempC, out.humidity, out.windKmh,
                  out.weatherCode, out.timeLocal);
    return true;
}

// ---- main loop helpers --------------------------------------------------

static void refreshHeader() {
    char line[80];
    if (WiFi.status() == WL_CONNECTED) {
        snprintf(line, sizeof line, "WEATHER  *  %s  *  %d dBm",
                 WEATHER_LABEL, WiFi.RSSI());
        updateHeader(line, TFT_GREEN);
    } else {
        updateHeader("DISCONNECTED  *  reconnecting...", TFT_RED);
    }
}

void setup() {
    Serial.begin(115200);
    delay(400);
    Serial.println("\n=== 08-http-text ===");

    tft.init();
    tft.setRotation(1);
    pinMode(27, OUTPUT);
    digitalWrite(27, HIGH);
    drawStaticChrome();

    updateHeader("CONNECTING to WiFi...", TFT_YELLOW);
    drawTemperature(NAN);
    drawCondition("");
    drawDetails(-1, NAN);
    drawFooter("--:--", REFRESH_MS);

    if (!connectWiFi()) {
        updateHeader("WIFI FAILED  *  rebooting in 5s", TFT_RED);
        delay(5000);
        ESP.restart();
    }

    refreshHeader();
}

void loop() {
    static uint32_t lastFooter = 0;

    // Reconnect WiFi if it dropped.
    if (WiFi.status() != WL_CONNECTED) {
        updateHeader("RECONNECTING...", TFT_YELLOW);
        WiFi.reconnect();
        delay(2000);
        if (WiFi.status() == WL_CONNECTED) {
            refreshHeader();
        }
    }

    // Fetch on first boot, then every REFRESH_MS on success or
    // RETRY_MS on failure. g_lastFetchMs is updated unconditionally,
    // which is what gates both branches.
    uint32_t since = millis() - g_lastFetchMs;
    uint32_t gate  = g_haveOne ? REFRESH_MS : RETRY_MS;
    bool firstShot = !g_haveOne && g_lastFetchMs == 0;
    if ((firstShot || since >= gate) && WiFi.status() == WL_CONNECTED) {
        Reading r;
        if (fetchWeather(r)) {
            g_last = r;
            g_haveOne = true;
            redrawReading(g_last);
        } else if (!g_haveOne) {
            updateHeader("FETCH FAILED  *  retrying...", TFT_RED);
        }
        g_lastFetchMs = millis();
        if (g_haveOne || WiFi.status() == WL_CONNECTED) {
            refreshHeader();
        }
    }

    // Tick the footer countdown once per second.
    if (millis() - lastFooter >= FOOTER_TICK_MS) {
        lastFooter = millis();
        uint32_t since = millis() - g_lastFetchMs;
        uint32_t remaining = (since >= REFRESH_MS) ? 0 : (REFRESH_MS - since);
        drawFooter(g_haveOne ? g_last.timeLocal : "--:--", remaining);
    }

    delay(50);
}
