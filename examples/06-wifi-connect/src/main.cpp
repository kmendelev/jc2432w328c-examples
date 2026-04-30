// 06-wifi-connect
//
// Connect to a 2.4 GHz WPA2 network and show the association state on
// the screen. Refreshes the RSSI and free-heap readouts every 2 s so
// you can watch them drift.
//
// Screen layout (landscape 320x240):
//   +-----------------------------------------------------+
//   | WiFi                                                |
//   +-----------------------------------------------------+
//   | SSID:   your-network                                |
//   | State:  CONNECTED                                   |
//   | IP:     192.168.1.42                                |
//   | RSSI:   -57 dBm  (good)                             |
//   | MAC:    88:57:21:45:96:5C                           |
//   | Heap:   218 KB                                      |
//   +-----------------------------------------------------+

#include <Arduino.h>
#include <WiFi.h>
#include <TFT_eSPI.h>
#include "secrets.h"

static TFT_eSPI tft;

static constexpr int SCREEN_W = 320;
static constexpr int SCREEN_H = 240;

// Layout constants: labels fixed-width left column, values fill the rest.
static constexpr int HEADER_H  = 30;
static constexpr int ROW_H     = 26;
static constexpr int LABEL_X   = 10;
static constexpr int VALUE_X   = 100;
static constexpr int FIRST_ROW = HEADER_H + 12;

static constexpr uint32_t CONNECT_TIMEOUT_MS = 20000;
static constexpr uint32_t RETRY_DELAY_MS     = 5000;
static constexpr uint32_t REFRESH_MS         = 2000;

// Qualitative RSSI band: the same dBm number means different things
// depending on how close you are.
static const char* rssiBand(int rssi) {
    if (rssi >= -55) return "strong";
    if (rssi >= -67) return "good";
    if (rssi >= -75) return "ok";
    if (rssi >= -85) return "weak";
    return "marginal";
}

// ---- rendering ---------------------------------------------------------

static int currentRow = 0;

static void drawHeader() {
    tft.fillRect(0, 0, SCREEN_W, HEADER_H, TFT_NAVY);
    tft.setTextColor(TFT_WHITE, TFT_NAVY);
    tft.setTextSize(2);
    tft.setTextDatum(MC_DATUM);
    tft.drawString("WiFi", SCREEN_W / 2, HEADER_H / 2);
    tft.setTextDatum(TL_DATUM);
}

static int rowY(int row) { return FIRST_ROW + row * ROW_H; }

static void drawLabel(int row, const char* label) {
    tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
    tft.setTextSize(2);
    tft.setCursor(LABEL_X, rowY(row));
    tft.print(label);
}

static void drawValue(int row, const char* value, uint16_t color = TFT_WHITE) {
    tft.setTextColor(color, TFT_BLACK);
    tft.setTextSize(2);
    tft.setTextDatum(ML_DATUM);
    tft.setTextPadding(SCREEN_W - VALUE_X - 4);
    tft.drawString(value, VALUE_X, rowY(row) + 7);
    tft.setTextPadding(0);
    tft.setTextDatum(TL_DATUM);
}

// ---- state machine -----------------------------------------------------

enum class State { CONNECTING, CONNECTED, FAILED };
static State g_state = State::CONNECTING;
static uint32_t g_stateStart = 0;
static uint32_t g_lastRefresh = 0;

static void startConnect() {
    WiFi.mode(WIFI_STA);
    WiFi.disconnect(true, true);   // clear cached credentials & state
    delay(100);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    g_state = State::CONNECTING;
    g_stateStart = millis();
    Serial.printf("WiFi.begin(\"%s\", ...) — waiting for association\n", WIFI_SSID);

    drawValue(0, WIFI_SSID, TFT_WHITE);
    drawValue(1, "CONNECTING", TFT_YELLOW);
    drawValue(2, "-", TFT_DARKGREY);
    drawValue(3, "-", TFT_DARKGREY);
    drawValue(4, WiFi.macAddress().c_str(), TFT_WHITE);
    drawValue(5, "-", TFT_DARKGREY);
}

static void onConnected() {
    IPAddress ip = WiFi.localIP();
    char ipStr[24]; snprintf(ipStr, sizeof ipStr, "%u.%u.%u.%u",
                             ip[0], ip[1], ip[2], ip[3]);

    int rssi = WiFi.RSSI();
    char rssiStr[32]; snprintf(rssiStr, sizeof rssiStr, "%d dBm  (%s)",
                               rssi, rssiBand(rssi));

    uint32_t heap = ESP.getFreeHeap() / 1024;
    char heapStr[16]; snprintf(heapStr, sizeof heapStr, "%u KB", (unsigned)heap);

    drawValue(1, "CONNECTED", TFT_GREEN);
    drawValue(2, ipStr,       TFT_WHITE);
    drawValue(3, rssiStr,     TFT_WHITE);
    drawValue(4, WiFi.macAddress().c_str(), TFT_WHITE);
    drawValue(5, heapStr,     TFT_WHITE);

    Serial.printf("associated: IP=%s, RSSI=%d dBm, MAC=%s\n",
                  ipStr, rssi, WiFi.macAddress().c_str());
}

static void onFailed() {
    drawValue(1, "FAILED (retrying)", TFT_RED);
    Serial.println("association timed out; will retry");
}

static void refreshConnectedFields() {
    int rssi = WiFi.RSSI();
    char rssiStr[32]; snprintf(rssiStr, sizeof rssiStr, "%d dBm  (%s)",
                               rssi, rssiBand(rssi));
    uint32_t heap = ESP.getFreeHeap() / 1024;
    char heapStr[16]; snprintf(heapStr, sizeof heapStr, "%u KB", (unsigned)heap);

    drawValue(3, rssiStr, TFT_WHITE);
    drawValue(5, heapStr, TFT_WHITE);
}

// Animate "CONNECTING" with a cycling dot count so you can see the
// sketch is alive and waiting, not hung.
static void animateConnecting() {
    static uint32_t lastTick = 0;
    static int dots = 0;
    if (millis() - lastTick < 400) return;
    lastTick = millis();
    dots = (dots + 1) % 4;
    char s[24] = "CONNECTING";
    for (int i = 0; i < dots; i++) strncat(s, ".", sizeof s - strlen(s) - 1);
    drawValue(1, s, TFT_YELLOW);
}

// ---- setup / loop ------------------------------------------------------

void setup() {
    Serial.begin(115200);
    delay(400);
    Serial.println("\n=== 06-wifi-connect ===");

    tft.init();
    tft.setRotation(1);
    tft.fillScreen(TFT_BLACK);
    pinMode(27, OUTPUT);
    digitalWrite(27, HIGH);

    drawHeader();
    drawLabel(0, "SSID:");
    drawLabel(1, "State:");
    drawLabel(2, "IP:");
    drawLabel(3, "RSSI:");
    drawLabel(4, "MAC:");
    drawLabel(5, "Heap:");

    startConnect();
}

void loop() {
    switch (g_state) {
        case State::CONNECTING: {
            animateConnecting();
            if (WiFi.status() == WL_CONNECTED) {
                g_state = State::CONNECTED;
                g_stateStart = millis();
                g_lastRefresh = millis();
                onConnected();
            } else if (millis() - g_stateStart > CONNECT_TIMEOUT_MS) {
                g_state = State::FAILED;
                g_stateStart = millis();
                onFailed();
            }
            break;
        }
        case State::CONNECTED: {
            // Detect a dropout and fall back to CONNECTING.
            if (WiFi.status() != WL_CONNECTED) {
                Serial.println("connection dropped; reconnecting");
                startConnect();
                break;
            }
            if (millis() - g_lastRefresh >= REFRESH_MS) {
                g_lastRefresh = millis();
                refreshConnectedFields();
            }
            break;
        }
        case State::FAILED: {
            if (millis() - g_stateStart > RETRY_DELAY_MS) {
                startConnect();
            }
            break;
        }
    }
    delay(10);
}
