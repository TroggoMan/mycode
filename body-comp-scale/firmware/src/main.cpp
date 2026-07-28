// Body composition scale firmware.
//
// On trigger (button press, or "SCAN" write over BLE in a future revision):
//   1. read weight from the load cells
//   2. for each of the 5 segments (Segments.h), point the muxes at that
//      electrode set and run a full AD5933 frequency sweep
//   3. convert raw (real, imag) codes to impedance (R, X) using the
//      calibration gain factor/phase offset
//   4. emit one JSON object over BLE with weight + all segment/frequency
//      impedance points; the companion app (analysis/) does the Cole fit,
//      body-fat estimate, hydration index and trend storage.
//
// This file is the orchestration layer; see docs/hardware.md for the
// physical build and docs/algorithms.md for what the companion app does
// with this payload.
#include <Arduino.h>
#include <Wire.h>
#include <math.h>
#include "AD5933.h"
#include "Multiplexer.h"
#include "Segments.h"
#include "ScaleWeight.h"
#include "BLETransport.h"

// ---- Pin assignments -- adjust to your specific board ----
// Only 5 GPIO needed total on the MCU itself: mux control moved off direct
// GPIO onto an MCP23017 I2C expander (see Multiplexer.h), which is what
// makes the same firmware fit both a pin-scarce ESP32-C3 and a pin-rich
// classic ESP32. Select the target board with `pio run -e <env>` (see
// platformio.ini) -- that sets BOARD_ESP32_C3 or BOARD_ESP32_WROOM32.
#if defined(BOARD_ESP32_C3)
// "ESP32-C3" covers many different board layouts (DevKitM-1, "SuperMini",
// assorted clones); these avoid the common strapping pins (GPIO2/8/9) and
// native-USB pins (GPIO18/19 on boards that use them), but check your
// specific board's pinout diagram before wiring -- not a guarantee for
// your exact module.
static const uint8_t PIN_I2C_SDA = 4;   // shared bus: AD5933 (0x0D) + MCP23017 (0x20)
static const uint8_t PIN_I2C_SCL = 5;
static const uint8_t PIN_HX711_DOUT = 6;
static const uint8_t PIN_HX711_SCK = 7;
static const uint8_t PIN_TRIGGER_BUTTON = 10;
#elif defined(BOARD_ESP32_WROOM32)
// Classic ESP32 dev board pinout. GPIO21/22 are the conventional default
// I2C pins on most WROOM-32 devkits; GPIO16/17 and GPIO4 are commonly
// free general-purpose pins (avoid if your specific board uses 16/17 for
// PSRAM, e.g. some WROVER variants).
static const uint8_t PIN_I2C_SDA = 21;  // shared bus: AD5933 (0x0D) + MCP23017 (0x20)
static const uint8_t PIN_I2C_SCL = 22;
static const uint8_t PIN_HX711_DOUT = 16;
static const uint8_t PIN_HX711_SCK = 17;
static const uint8_t PIN_TRIGGER_BUTTON = 4;
#else
#error "Define BOARD_ESP32_C3 or BOARD_ESP32_WROOM32 (see platformio.ini environments)"
#endif

// ---- Calibration -- fill in from a one-time run against known resistors ----
// Run once per frequency point with the mux pointed at a precision resistor
// instead of an electrode pair (see AD5933::calibrateGainFactor), then
// hardcode the results here. A single mid-range resistor (e.g. 500 ohm)
// is a reasonable starting point; two-point calibration (low + high
// reference resistors) improves accuracy across the wide impedance range
// whole-body vs. single-limb segments cover -- see docs/algorithms.md.
struct CalPoint { double freqHz; double gainFactor; double phaseOffset; };
static CalPoint CALIBRATION[FREQ_POINT_COUNT] = {
    {5000,   0.0, 0.0},
    {10000,  0.0, 0.0},
    {25000,  0.0, 0.0},
    {50000,  0.0, 0.0},
    {100000, 0.0, 0.0},
    {150000, 0.0, 0.0},
    {250000, 0.0, 0.0},
}; // TODO: populate before first real use -- uncalibrated output is relative, not ohms.

AD5933 ad5933;
Multiplexer mux;
ScaleWeight scale(PIN_HX711_DOUT, PIN_HX711_SCK);
BLETransport ble;

void setup() {
    Serial.begin(115200);
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);

    pinMode(PIN_TRIGGER_BUTTON, INPUT_PULLUP);

    ad5933.begin();
    if (!mux.begin()) {
        Serial.println("MCP23017 not found on I2C bus -- check wiring/address");
    }
    scale.begin();
    // scale.setCalibration(zeroOffset, countsPerKg); // TODO: fill in after taring with a known weight
    ble.begin("BodyCompScale");

    Serial.println("Body composition scale ready.");
}

double codeToOhms(int16_t real, int16_t imag, const CalPoint &cal, double &phaseOut) {
    double magnitude = sqrt((double)real * real + (double)imag * imag);
    if (magnitude <= 0 || cal.gainFactor <= 0) return NAN;
    double impedanceOhm = 1.0 / (magnitude * cal.gainFactor);
    phaseOut = atan2((double)imag, (double)real) - cal.phaseOffset;
    return impedanceOhm;
}

void runFullScan() {
    float weightKg = scale.readKg();

    String json = "{";
    json += "\"weight_kg\":" + String(weightKg, 2) + ",";
    json += "\"segments\":[";

    AD5933::Point points[FREQ_POINT_COUNT];

    for (uint8_t s = 0; s < SEGMENT_COUNT; s++) {
        mux.applySegment(SEGMENTS[s]);

        double incFreq = (FREQ_POINTS_HZ[FREQ_POINT_COUNT - 1] - FREQ_POINTS_HZ[0]) / (FREQ_POINT_COUNT - 1);
        bool ok = ad5933.sweep(FREQ_POINTS_HZ[0], incFreq, FREQ_POINT_COUNT - 1, 15, points);

        json += "{\"name\":\"" + String(SEGMENTS[s].name) + "\",\"points\":[";
        for (uint8_t f = 0; f < FREQ_POINT_COUNT; f++) {
            double phase = 0;
            double zOhm = ok ? codeToOhms(points[f].real, points[f].imag, CALIBRATION[f], phase) : NAN;
            double rOhm = ok ? zOhm * cos(phase) : NAN;
            double xOhm = ok ? -zOhm * sin(phase) : NAN;

            json += "{\"hz\":" + String(FREQ_POINTS_HZ[f], 0)
                  + ",\"r\":" + String(rOhm, 2)
                  + ",\"x\":" + String(xOhm, 2) + "}";
            if (f < FREQ_POINT_COUNT - 1) json += ",";
        }
        json += "]}";
        if (s < SEGMENT_COUNT - 1) json += ",";
    }
    json += "]}";

    Serial.println(json);
    ble.sendJson(json);
}

void loop() {
    if (digitalRead(PIN_TRIGGER_BUTTON) == LOW) {
        delay(30); // debounce
        if (digitalRead(PIN_TRIGGER_BUTTON) == LOW) {
            runFullScan();
            delay(1000);
        }
    }
    delay(10);
}
