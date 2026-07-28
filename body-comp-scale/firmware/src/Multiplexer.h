// Drives 4x CD74HC4067 electrode muxes (I+, I-, V+, V-) through a single
// MCP23017 16-bit I2C GPIO expander instead of 16 direct microcontroller
// pins. This is what makes the design portable to low-pin-count boards
// like the ESP32-C3 -- the MCU only needs the shared I2C bus (already
// used for the AD5933) plus whatever's left for HX711 + a trigger button.
//
// Pin mapping (MCP23017 pin -> mux select bus, 4 bits each):
//   0-3   (GPA0-3) -> I+ mux  S0-S3
//   4-7   (GPA4-7) -> I- mux  S0-S3
//   8-11  (GPB0-3) -> V+ mux  S0-S3
//   12-15 (GPB4-7) -> V- mux  S0-S3
//
// Tie each CD74HC4067's active-low EN pin directly to GND (always
// enabled) -- no expander or MCU pin needed for that.
#pragma once
#include <Arduino.h>
#include <Adafruit_MCP23X17.h>
#include "Segments.h"

class Multiplexer {
public:
    // Default 0x20 assumes the MCP23017's A0-A2 address pins are tied low.
    bool begin(uint8_t mcpI2cAddr = 0x20) {
        if (!mcp_.begin_I2C(mcpI2cAddr)) return false;
        for (uint8_t pin = 0; pin < 16; pin++) {
            mcp_.pinMode(pin, OUTPUT);
        }
        return true;
    }

    // Switch order matters: break current-carrying connections before
    // making new ones to avoid transiently shorting two electrodes
    // together through the mux during transition.
    void applySegment(const SegmentConfig &segment) {
        selectChannel(I_PLUS_BASE, 15);  // park on an unused channel first
        selectChannel(I_MINUS_BASE, 15);
        delay(1);
        selectChannel(I_PLUS_BASE, segment.iPlus);
        selectChannel(I_MINUS_BASE, segment.iMinus);
        selectChannel(V_PLUS_BASE, segment.vPlus);
        selectChannel(V_MINUS_BASE, segment.vMinus);
        delay(5); // let sense lines settle before the AD5933 sweep starts
    }

private:
    static constexpr uint8_t I_PLUS_BASE = 0;
    static constexpr uint8_t I_MINUS_BASE = 4;
    static constexpr uint8_t V_PLUS_BASE = 8;
    static constexpr uint8_t V_MINUS_BASE = 12;

    Adafruit_MCP23X17 mcp_;

    void selectChannel(uint8_t baseExpanderPin, uint8_t channel) {
        mcp_.digitalWrite(baseExpanderPin + 0, (channel >> 0) & 0x01);
        mcp_.digitalWrite(baseExpanderPin + 1, (channel >> 1) & 0x01);
        mcp_.digitalWrite(baseExpanderPin + 2, (channel >> 2) & 0x01);
        mcp_.digitalWrite(baseExpanderPin + 3, (channel >> 3) & 0x01);
    }
};
