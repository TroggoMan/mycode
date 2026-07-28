// Thin wrapper around the bogde/HX711 library (see platformio.ini lib_deps).
// Standard 4-load-cell bathroom scale wiring: all four cells summed into
// one HX711 via a single Wheatstone bridge (the usual DIY bathroom scale
// approach) rather than reading each corner independently.
#pragma once
#include <HX711.h>

class ScaleWeight {
public:
    ScaleWeight(uint8_t doutPin, uint8_t sckPin) : dout_(doutPin), sck_(sckPin) {}

    void begin() {
        hx_.begin(dout_, sck_);
    }

    // Run once with a known weight on the platform, then hardcode the
    // resulting value (weight_known / (raw_reading - zeroOffset)).
    void setCalibration(long zeroOffset, float countsPerKg) {
        zeroOffset_ = zeroOffset;
        countsPerKg_ = countsPerKg;
    }

    void tareToZero() {
        zeroOffset_ = hx_.read_average(10);
    }

    // Returns NAN if the sensor isn't ready within the timeout.
    float readKg() {
        if (!hx_.wait_ready_timeout(500)) return NAN;
        long raw = hx_.read_average(5);
        return (raw - zeroOffset_) / countsPerKg_;
    }

private:
    uint8_t dout_, sck_;
    HX711 hx_;
    long zeroOffset_ = 0;
    float countsPerKg_ = 1.0f;
};
