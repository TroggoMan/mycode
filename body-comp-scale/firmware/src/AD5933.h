// Minimal AD5933 impedance-converter driver.
//
// Register addresses and control-register command nibbles below are
// transcribed from the commonly published AD5933 register map used by
// most community Arduino drivers (e.g. mjmeli/arduino-ad5933). Before
// flashing to real hardware, cross-check them against the AD5933
// datasheet revision for your part -- in particular the temperature
// register address is known to vary slightly between sources, which is
// why readTemperature() is intentionally omitted here (unused by this
// project and not worth shipping unverified).
#pragma once
#include <Arduino.h>
#include <Wire.h>

class AD5933 {
public:
    enum class Range {
        RANGE_2V = 0x00,
        RANGE_1V = 0x06,   // verify exact bit pattern against datasheet Table 13 for your desired excitation range
        RANGE_400MV = 0x04,
        RANGE_200MV = 0x02,
    };

    struct Point {
        double frequencyHz;
        int16_t real;
        int16_t imag;
    };

    explicit AD5933(uint8_t i2cAddr = 0x0D, uint32_t mclkHz = 16000000UL)
        : addr_(i2cAddr), mclk_(mclkHz) {}

    bool begin();

    // One-time calibration against a known precision resistor. Run this
    // with the mux pointed at a resistor of known value (instead of an
    // electrode pair) at every frequency point you intend to use, and
    // store the resulting gain factors (see analysis/ for how they're
    // consumed) -- see docs/algorithms.md and AD5933 app note AN-1252
    // ("Calibration and Curve Fitting") for the underlying method.
    bool calibrateGainFactor(double freqHz, double knownResistanceOhm,
                              double &gainFactorOut, double &phaseOffsetOut);

    // Runs a full hardware sweep (startFreq .. startFreq + numIncrements*incFreq)
    // and appends one Point per step to out. Returns false on I2C/timeout error.
    bool sweep(double startFreqHz, double incFreqHz, uint16_t numIncrements,
               uint16_t settlingCycles, Point *out);

    void powerDown();
    void standby();

private:
    uint8_t addr_;
    uint32_t mclk_;

    bool writeReg(uint8_t reg, uint8_t value);
    bool readReg(uint8_t reg, uint8_t &value);
    bool readReg16(uint8_t regHigh, int16_t &value);
    bool writeBlock(uint8_t startReg, const uint8_t *data, uint8_t len);
    bool waitStatusBit(uint8_t mask, uint32_t timeoutMs = 200);

    uint32_t freqToCode(double freqHz) const;

    static constexpr uint8_t REG_CONTROL_HB = 0x80;
    static constexpr uint8_t REG_CONTROL_LB = 0x81;
    static constexpr uint8_t REG_START_FREQ = 0x82;   // 3 bytes
    static constexpr uint8_t REG_FREQ_INC = 0x85;     // 3 bytes
    static constexpr uint8_t REG_NUM_INC = 0x88;      // 2 bytes
    static constexpr uint8_t REG_SETTLE = 0x8A;       // 2 bytes
    static constexpr uint8_t REG_STATUS = 0x8F;
    static constexpr uint8_t REG_REAL = 0x94;         // 2 bytes
    static constexpr uint8_t REG_IMAG = 0x96;         // 2 bytes

    static constexpr uint8_t CMD_INIT_START_FREQ = 0x10;   // upper nibble 0x1, shifted into control HB
    static constexpr uint8_t CMD_START_SWEEP = 0x20;
    static constexpr uint8_t CMD_INCREMENT_FREQ = 0x30;
    static constexpr uint8_t CMD_REPEAT_FREQ = 0x40;
    static constexpr uint8_t CMD_POWER_DOWN = 0xA0;
    static constexpr uint8_t CMD_STANDBY = 0xB0;
    static constexpr uint8_t CMD_NO_OP = 0x00;
    static constexpr uint8_t CTRL_RESET_BIT = 0x10;         // lives in REG_CONTROL_LB, bit 4
    static constexpr uint8_t CTRL_CLOCK_INTERNAL = 0x00;    // bit 3 of LB: 0 = internal clock

    static constexpr uint8_t STATUS_DATA_VALID = 0x02;
    static constexpr uint8_t STATUS_SWEEP_DONE = 0x04;
};
