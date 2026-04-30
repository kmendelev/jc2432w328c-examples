# 06-wifi-connect — flash and run

Display + WiFi. No touch.

## First-time setup

**Before `pio run`**, create `src/secrets.h` from the template:

```bash
cp src/secrets.h.example src/secrets.h
```

Edit `src/secrets.h` and set:

```c
#define WIFI_SSID     "your-2.4GHz-network"
#define WIFI_PASSWORD "your-password"
```

The real `secrets.h` is gitignored; the `.example` is the one that's
checked in.

Notes:
- ESP32 only supports 2.4 GHz networks, not 5 GHz.
- WPA2-PSK is the target; WPA3 may or may not work depending on
  your AP.
- Open networks: use an empty string `""` for the password.

## Build and flash

From inside this directory:

```bash
pio run -t upload -t monitor
```

See [`../CLAUDE.md`](../CLAUDE.md) for port-selection notes.

## What you should see

Serial:

```
=== 06-wifi-connect ===
WiFi.begin("your-network", ...) — waiting for association
associated: IP=192.168.1.42, RSSI=-57 dBm, MAC=88:57:21:45:96:5C
```

On the screen: "WiFi" header, six-row status table. State animates
`CONNECTING.` → `..` → `...` for up to 20 s, then either turns green
`CONNECTED` with IP/RSSI filled in, or red `FAILED (retrying)` and
retries after 5 s. Full description in [`README.md`](./README.md).

## If something is wrong

- **Build error: `secrets.h: No such file or directory`** — you
  skipped the setup step. Copy `src/secrets.h.example` to
  `src/secrets.h` and fill in credentials.
- **Forever stuck on `CONNECTING...`** — almost always wrong
  password or wrong SSID. Double-check the string in `secrets.h`.
  Router WiFi debug logs often show "association failed" for bad
  creds.
- **State flips between CONNECTED and CONNECTING repeatedly** —
  weak signal. RSSI should read `-80 dBm` or worse. Move the board
  closer to the AP.
- **`FAILED` on first attempt but `CONNECTED` on retry** — a
  specific AP/chip timing quirk; the retry loop is there for this.
  No action needed.
- **Wrong band (router has same SSID on 2.4 and 5 GHz)** — if your
  AP lets you, disable band-steering or use a 2.4-only SSID. The
  ESP32 can't see 5 GHz at all.
