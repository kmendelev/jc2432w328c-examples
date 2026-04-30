# 08 — HTTP text (weather dashboard)

## What this teaches

Pull live data from a public HTTPS API, parse the JSON, and render
the result on the panel. Three new ideas on top of `07-ntp-clock`:

1. **HTTPS GET on the ESP32.** `WiFiClientSecure` + `HTTPClient`
   handle TLS and the request/response state machine. We use
   `setInsecure()` to skip cert verification — fine for a public
   read-only endpoint, not fine for production.
2. **JSON parsing with ArduinoJson v7.** A flexible `JsonDocument`
   that grows on demand, plus the `value | default` syntax for
   safely extracting fields that might be missing.
3. **A real-world data quirk.** Open-Meteo serves `Transfer-Encoding:
   chunked`, which means `HTTPClient::getStream()` would hand the
   parser raw chunk-size lines. The fix is `getString()` (decoded
   body), not the stream.

## Setup

Same `secrets.h` flow as the previous examples, plus location:

```bash
cp src/secrets.h.example src/secrets.h
# then edit src/secrets.h:
#   WIFI_SSID, WIFI_PASSWORD     — same as 06/07
#   WEATHER_LAT, WEATHER_LON     — decimal degrees, signed
#   WEATHER_LABEL                — friendly name shown in header
```

The defaults point at San Francisco. Open-Meteo doesn't require an
API key; lat/long is the only thing it needs.

## How it works

### The API call

We hit one URL and parse one JSON object:

```
GET https://api.open-meteo.com/v1/forecast
    ?latitude=37.7749&longitude=-122.4194
    &current=temperature_2m,relative_humidity_2m,weather_code,wind_speed_10m
    &timezone=auto
```

`timezone=auto` makes Open-Meteo infer the IANA zone from the
coordinates, which is why the `current.time` field comes back as
local time (`2026-04-29T23:30`) and not UTC.

The response is ~400 bytes:

```json
{
  "current": {
    "time": "2026-04-29T23:30",
    "temperature_2m": 11.6,
    "relative_humidity_2m": 87,
    "weather_code": 0,
    "wind_speed_10m": 15.0
  }
}
```

### TLS without certificate pinning

```cpp
WiFiClientSecure client;
client.setInsecure();
```

`setInsecure()` tells mbedTLS to accept *any* server cert as long as
the handshake completes. The connection is still encrypted on the
wire — a passive listener can't read it — but a man-in-the-middle
with their own cert could. For pulling public weather data, the
trade-off is reasonable: no need to ship an up-to-date CA bundle in
flash, no surprise breakage when LetsEncrypt rotates roots.

For an example that needs real verification, you'd `setCACert()`
with the PEM of the issuing root, or `setCertBundle()` with a
multi-root bundle compiled into flash.

### The chunked-encoding gotcha

This was a live debugging moment. The first version of the sketch
used:

```cpp
deserializeJson(doc, http.getStream());   // BAD on chunked responses
```

…and got `JSON parse failed: InvalidInput` despite an `HTTP 200`.

What happened: Open-Meteo replies with `Transfer-Encoding: chunked`,
which interleaves the body with hex chunk-length lines like
`1c4\r\n` before each segment. `HTTPClient::getStream()` returns
the raw socket — those length markers go straight into ArduinoJson
and the parser rejects the input on the first non-JSON byte.

`HTTPClient::getString()` walks the chunk framing for you and gives
back the decoded body. The body is small enough that buffering it
to a `String` is cheap. **Rule of thumb: if a server might use
chunked encoding (most modern HTTP/1.1 servers do), prefer
`getString()` unless you have a memory reason to stream.**

### ArduinoJson v7 in one screen

```cpp
JsonDocument doc;
DeserializationError err = deserializeJson(doc, body);
if (err) { /* ... */ }

JsonObject cur = doc["current"];
float temp     = cur["temperature_2m"]      | NAN;
int   humidity = cur["relative_humidity_2m"]| -1;
```

Two things to notice:

- **No size argument.** v7's `JsonDocument` is dynamic. v6 needed
  `StaticJsonDocument<512>` or a heap budget; v7 grows the document
  as it parses. Simpler API, slightly more heap pressure — tracked
  by `ArduinoJson.h`'s allocator, not exposed.
- **The `| default` operator.** If `cur["temperature_2m"]` is
  missing, null, or the wrong type, `| NAN` returns `NAN` instead
  of zero. This makes "no data" visually distinct from "0.0°C".

### State + retry

The loop is a small timer:

- Fetch on first boot.
- If it succeeded, refetch in 5 minutes.
- If it failed, retry in 15 seconds (until first success).
- The footer counts down to the next attempt.

There's no exponential backoff. 15 s is short enough to recover
from a hiccup quickly without flooding the API; Open-Meteo is
generous to anonymous clients but not infinitely so.

## Things to notice

- **`HTTP 200` is not enough.** A 200 means the server answered, not
  that the body parses. Always check `DeserializationError` after
  `deserializeJson`.
- **Whose timezone?** `current.time` comes back in the *station's*
  timezone (`timezone=auto` resolves it from the coordinates), not
  the device's. We didn't `configTzTime` here at all — the API does
  the work. If you switched to `&timezone=GMT`, the time string
  would be UTC.
- **`setInsecure()` is honest about its trade-offs.** Watching the
  serial log you'll see no cert warnings — TLS still encrypts the
  payload. The trust model is "I'll talk to whoever picks up." For
  a thermometer, fine. For a credential, not fine.
- **Open-Meteo's lat/long resolves to the nearest grid cell.** You
  asked for 37.7749, -122.4194 (SF City Hall) and got back
  37.763, -122.413 — about 1.5 km off, the model resolution. The
  weather is an interpolation, not a measurement at your point.

## Customization

In `src/main.cpp`:

- **`REFRESH_MS` / `RETRY_MS`** — fetch cadences. 5 min / 15 s.
- **The `current=` query string** — Open-Meteo exposes 30+ current
  fields (apparent temperature, precipitation, pressure, …). Add
  them to the URL and pull the values from `cur[...]` the same way.
- **`labelFor()`** — WMO code → string. Trim or expand to fit your
  display width. Sizes 2 and 3 in TFT_eSPI's GLCD font are 12 and
  18 px wide per character, so a 150 px slot at size 2 fits ~12
  chars before clipping.

In `src/secrets.h`:

- **Different city.** Change `WEATHER_LAT/LON/LABEL`. No reflash
  question — just rebuild.
- **A different API entirely.** The skeleton here (HTTPS GET,
  `getString()`, ArduinoJson) is portable. Swap the URL and the
  field names; the flow is the same.

## Expected result

Serial:

```
=== 08-http-text ===
WiFi.begin("your-network", ...)
associated: IP=192.168.1.42, RSSI=-43
GET https://api.open-meteo.com/v1/forecast?latitude=37.7749&longitude=-122.4194&current=...
HTTP 200
parsed: 11.6C 87% 15.0km/h code=0 at 23:30
```

On the screen:

1. Green header `WEATHER  *  San Francisco  *  -43 dBm`.
2. Big white temperature on the left (`11.6C`), cyan condition
   label on the right (`Clear`).
3. Grey detail line: `Humidity: 87%   Wind: 15.0 km/h`.
4. Dark-grey footer counting down: `updated 23:30  *  next in 04:59`.

Every 5 minutes the temperature/condition redraw with fresh
numbers; on a transient WiFi or DNS hiccup you'll see
`FETCH FAILED  *  retrying...` and a 15-second retry.

## If something is wrong

- **Build error: `secrets.h: No such file or directory`** — copy
  `src/secrets.h.example` first.
- **`HTTP -1` repeatedly** — `WiFiClientSecure` couldn't open the
  TLS connection. Most often: DNS failure, captive portal between
  you and the Internet, or outbound 443 blocked.
- **`HTTP 200` then `JSON parse failed: InvalidInput`** — you
  switched back to `getStream()`. See the chunked-encoding section
  above.
- **`HTTP 400` / `HTTP 422`** — Open-Meteo rejected the URL.
  Usually a malformed lat/long string in `secrets.h` (e.g., a
  letter in there).
- **Temperature shows `--.-C` forever** — first fetch failed and
  none has succeeded since. Watch the serial log; the retry runs
  every 15 s.
