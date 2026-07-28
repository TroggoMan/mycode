// Controls 4x CD74HC4067 16-channel muxes, one per electrode role
// (I+, I-, V+, V-). Each mux only uses 8 of its 16 channels (one per
// electrode, see Segments.h). Select lines are independent per mux so any
// segment config in Segments.h can be applied in one shot.
#pragma once
#include <Arduino.h>
#include "Segments.h"

struct MuxPins {
    uint8_t s0, s1, s2, s3; // select lines
    uint8_t enable;         // active-low enable on CD74HC4067; tie low if unused
};

class Multiplexer {
public:
    Multiplexer(MuxPins iPlusMux, MuxPins iMinusMux, MuxPins vPlusMux, MuxPins vMinusMux)
        : iPlus_(iPlusMux), iMinus_(iMinusMux), vPlus_(vPlusMux), vMinus_(vMinusMux) {}

    void begin() {
        setupPins(iPlus_);
        setupPins(iMinus_);
        setupPins(vPlus_);
        setupPins(vMinus_);
    }

    // Switch order matters: break current-carrying connections before
    // making new ones to avoid transiently shorting two electrodes
    // together through the mux during transition.
    void applySegment(const SegmentConfig &segment) {
        selectChannel(iPlus_, 15);  // park on an unused channel first
        selectChannel(iMinus_, 15);
        delay(1);
        selectChannel(iPlus_, segment.iPlus);
        selectChannel(iMinus_, segment.iMinus);
        selectChannel(vPlus_, segment.vPlus);
        selectChannel(vMinus_, segment.vMinus);
        delay(5); // let sense lines settle before the AD5933 sweep starts
    }

private:
    MuxPins iPlus_, iMinus_, vPlus_, vMinus_;

    void setupPins(const MuxPins &m) {
        pinMode(m.s0, OUTPUT);
        pinMode(m.s1, OUTPUT);
        pinMode(m.s2, OUTPUT);
        pinMode(m.s3, OUTPUT);
        if (m.enable != 0xFF) {
            pinMode(m.enable, OUTPUT);
            digitalWrite(m.enable, LOW); // active-low enable
        }
    }

    void selectChannel(const MuxPins &m, uint8_t channel) {
        digitalWrite(m.s0, channel & 0x01);
        digitalWrite(m.s1, (channel >> 1) & 0x01);
        digitalWrite(m.s2, (channel >> 2) & 0x01);
        digitalWrite(m.s3, (channel >> 3) & 0x01);
    }
};
