# 06 — WiFi connect

## What this teaches

Bring the ESP32's radio up, associate to a WPA2 network, and show
association state + diagnostics on the screen. Also: a sane
reconnect loop for when the network drops.

This is the first example that needs `secrets.h` — if you get this
far, the WiFi examples that come after (`07-ntp-clock`, `08-http-text`,
`09-web-image`) will work too.

## Setup

**You must create `src/secrets.h` before building.** It's not checked
into the repo; the example ships with `src/secrets.h.example` as a
template.

```bash
cp src/secrets.h.example src/secrets.h
# then edit src/secrets.h:
#   #define WIFI_SSID     "your-network"
#   #define WIFI_PASSWORD "hunter2"
```

Notes on credentials:

- **2.4 GHz only.** The ESP32's radio doesn't do 5 GHz. If your
  router broadcasts the same SSID on both bands, the board will
  find the 2.4 GHz side automatically. If your 5 GHz and 2.4 GHz
  networks have different names, use the 2.4 GHz one.
- **WPA2-PSK is standard.** WPA3 works on some router/ESP32
  combinations but is less reliable; stick with WPA2 for a teaching
  example.
- **Open networks:** pass an empty string `""` for the password.

## How it works

### Three-state machine

```
         startConnect()
              v
        +-----+-----+
        |CONNECTING +----> animate dots, check WiFi.status(), check timeout
        +-----+-----+
              |
     associated ? timeout ?
              |           \
              v            v
        +----------+   +--------+
        |CONNECTED |   | FAILED |
        +----------+   +--------+
         v      v           |
     refresh  drop?         +-- wait 5s --> startConnect()
     RSSI/    reconnect
     heap
```

- **CONNECTING.** Animates `CONNECTING`, `CONNECTING.`,
  `CONNECTING..`, `CONNECTING...` every 400 ms. Checks
  `WiFi.status()` in the main loop; when it becomes `WL_CONNECTED`,
  jumps to CONNECTED. If the timeout fires first, jumps to FAILED.

- **CONNECTED.** Refreshes RSSI and free-heap every 2 seconds so
  you can watch signal strength change as you move the board
  around. Also handles spontaneous disconnects — if
  `WiFi.status()` leaves `WL_CONNECTED`, drop back to CONNECTING
  and retry.

- **FAILED.** Keeps the "FAILED (retrying)" banner up for 5
  seconds, then starts another CONNECTING attempt. No exponential
  backoff; 5 s is short enough that a user holding a router
  rebooting can watch the dashboard recover.

### Why `WiFi.disconnect(true, true)` before `WiFi.begin`

The first arg resets the radio; the second clears persistent
credentials the Arduino WiFi library caches in NVS. Without this,
a previous sketch's SSID can stick around and interfere with a
fresh connection attempt. A couple of lines that save a lot of
"works sometimes" confusion.

### RSSI bands

The code maps raw dBm into a qualitative label:

| dBm range | label      | reality                                  |
|-----------|------------|------------------------------------------|
| ≥ -55     | strong     | same room as the AP                      |
| -55..-67  | good       | expected indoor range                    |
| -67..-75  | ok         | across-the-house                         |
| -75..-85  | weak       | fringe; HTTP starts hiccupping           |
| < -85     | marginal   | connections drop, DNS timeouts           |

Move the board around the room and you'll see the number drift
~10 dBm in either direction — normal for 2.4 GHz indoors.

## Things to notice

- **Signal numbers are negative.** RSSI is always ≤ 0. `-40` is
  excellent; `-80` is bad. Easy to flip the intuition backwards if
  you haven't worked with dBm before.
- **The ESP32 radio and the TFT SPI don't interfere much.** They're
  on completely different pin banks, but on some boards the peak
  WiFi current draw causes display brownouts. If you see the panel
  dim during association on this board: you won't. It's been
  measured.
- **No UI while connecting.** The screen doesn't freeze during
  `WiFi.begin()` because we don't block on it — the main loop polls
  `WiFi.status()`. If you replaced the loop with a blocking
  `while (WiFi.status() != WL_CONNECTED) {}`, the dot animation
  would stop and the board would look hung for up to 20 seconds.
- **`ESP.getFreeHeap()` returns bytes.** We divide by 1024 for the
  display but the underlying value is per-byte. Fragmentation over
  hours can make this drift down even with no obvious leaks; fresh
  boots start at ~218 KB after WiFi is up.

## Customization

Near the top of `src/main.cpp`:

- **`CONNECT_TIMEOUT_MS`** — how long to wait for association.
  20 seconds is generous; most networks respond in 3-5 seconds.
- **`RETRY_DELAY_MS`** — how long to show the FAILED banner before
  retrying. Shorter = more aggressive; longer = more readable.
- **`REFRESH_MS`** — how often the RSSI/heap values update while
  connected. 2 seconds feels live without thrashing the display.
- **The rows** — swap out `MAC` for something you care about more,
  e.g., `WiFi.BSSID()` (the AP's MAC), or `WiFi.gatewayIP()`.

In `src/secrets.h`:

- **Multiple networks.** `WiFi.begin` only takes one SSID. For
  fallback, you'd need the `WiFiMulti` class (not shown here);
  simplest extension is an `#ifdef` selector in `secrets.h`.

## Expected result

Serial:

```
=== 06-wifi-connect ===
WiFi.begin("your-network", ...) — waiting for association
associated: IP=192.168.1.42, RSSI=-57 dBm, MAC=88:57:21:45:96:5C
```

On the screen:

1. Header "WiFi" in navy across the top.
2. A table of labels: SSID, State, IP, RSSI, MAC, Heap.
3. Values populate left-to-right: SSID immediately, State animates
   `CONNECTING.` → `..` → `...`, then within a few seconds State
   flips to green `CONNECTED` and IP / RSSI / Heap fill in.
4. RSSI and Heap refresh every 2 seconds thereafter.

If the SSID is wrong or the password is wrong, after 20 seconds
State flips to red `FAILED (retrying)`, waits 5 seconds, and tries
again.
