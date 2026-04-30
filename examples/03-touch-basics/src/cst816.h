// cst816.h — minimal driver for the CST816T/S capacitive touch controller
// as wired on the JC2432W328C board. Copy this file verbatim into any
// example that needs touch input; each example stays self-contained.
//
// Confirmed pins on this board:
//   SDA = 33   SCL = 32   RST = 25   IRQ = 36   I2C addr = 0x15
//
// Usage:
//   CST816 touch;
//   if (!touch.begin()) Serial.println("touch init failed");
//   ...
//   auto s = touch.poll();
//   if (s.valid) {
//       int sx, sy;
//       CST816::toLandscape(s.x, s.y, sx, sy);   // only at setRotation(1)
//       ...
//   }
//
// Coordinates come out of the chip in the *native portrait frame*
// (0..239, 0..319). Use toLandscape() to translate into the screen
// frame you actually draw in when setRotation(1) is active.

#pragma once

#include <Arduino.h>
#include <Wire.h>

class CST816 {
public:
    static constexpr uint8_t ADDR    = 0x15;
    static constexpr int     SDA_PIN = 33;
    static constexpr int     SCL_PIN = 32;
    static constexpr int     RST_PIN = 25;
    static constexpr int     IRQ_PIN = 36;

    // The chip's event bits (XH register, bits 7:6).
    enum Event : uint8_t { PRESS = 0, CONTACT = 2, LIFT = 1, NONE = 0xFF };

    struct Sample {
        bool     valid;    // true when a finger was reported
        Event    event;    // press / contact / lift
        uint16_t x;        // native portrait coords (0..239)
        uint16_t y;        // native portrait coords (0..319)
        uint8_t  gesture;  // raw gesture byte (0=none, 5=click, ...)
    };

    bool begin() {
        // Reset pulse: LOW ~10 ms, HIGH, wait ~100 ms for the chip to boot.
        pinMode(RST_PIN, OUTPUT);
        digitalWrite(RST_PIN, LOW);  delay(20);
        digitalWrite(RST_PIN, HIGH); delay(100);
        pinMode(IRQ_PIN, INPUT);

        Wire.end();
        if (!Wire.begin(SDA_PIN, SCL_PIN, 400000)) return false;
        delay(10);

        uint8_t id;
        if (!readReg(0xA7, id)) return false;
        _chipId = id;

        // Keep the chip awake between polls; enable motion + all IRQ sources.
        writeReg(0xFE, 0x01);   // DisAutoSleep
        writeReg(0xEC, 0x01);   // MotionMask
        writeReg(0xFA, 0x70);   // IrqCtl: all IRQ types enabled
        return true;
    }

    uint8_t chipId() const { return _chipId; }

    Sample poll() {
        Sample s{};
        s.event = NONE;

        // Read 7 consecutive registers starting at 0x00. Byte layout:
        //   [0] reserved   [1] GestureID   [2] FingerNum
        //   [3] XH (event bits + x-high)   [4] XL
        //   [5] YH (y-high)                [6] YL
        uint8_t b[7];
        Wire.beginTransmission(ADDR);
        Wire.write(0x00);
        if (Wire.endTransmission(false) != 0) return s;
        if (Wire.requestFrom(ADDR, (uint8_t)7) != 7) return s;
        for (int i = 0; i < 7; i++) b[i] = Wire.read();

        s.gesture = b[1];
        uint8_t finger = b[2];
        if (finger == 0) return s;

        uint8_t evBits = (b[3] >> 6) & 0x03;
        s.event = (evBits == 0) ? PRESS : (evBits == 2) ? CONTACT : LIFT;
        s.x = ((b[3] & 0x0F) << 8) | b[4];
        s.y = ((b[5] & 0x0F) << 8) | b[6];
        s.valid = true;
        return s;
    }

    // Convert native portrait (240x320) to landscape (320x240) screen
    // coordinates, assuming tft.setRotation(1) with USB on the left.
    // Empirically validated on this board with corner taps.
    static void toLandscape(uint16_t nx, uint16_t ny, int& sx, int& sy) {
        sx = (int)ny;
        sy = 239 - (int)nx;
    }

private:
    bool writeReg(uint8_t r, uint8_t v) {
        Wire.beginTransmission(ADDR);
        Wire.write(r);
        Wire.write(v);
        return Wire.endTransmission() == 0;
    }
    bool readReg(uint8_t r, uint8_t& v) {
        Wire.beginTransmission(ADDR);
        Wire.write(r);
        if (Wire.endTransmission(false) != 0) return false;
        if (Wire.requestFrom(ADDR, (uint8_t)1) != 1) return false;
        v = Wire.read();
        return true;
    }

    uint8_t _chipId = 0;
};
