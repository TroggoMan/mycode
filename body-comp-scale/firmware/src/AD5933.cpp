#include "AD5933.h"
#include <math.h>

bool AD5933::writeReg(uint8_t reg, uint8_t value) {
    Wire.beginTransmission(addr_);
    Wire.write(reg);
    Wire.write(value);
    return Wire.endTransmission() == 0;
}

bool AD5933::readReg(uint8_t reg, uint8_t &value) {
    Wire.beginTransmission(addr_);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom((int)addr_, 1) != 1) return false;
    value = Wire.read();
    return true;
}

bool AD5933::readReg16(uint8_t regHigh, int16_t &value) {
    uint8_t hi, lo;
    if (!readReg(regHigh, hi)) return false;
    if (!readReg(regHigh + 1, lo)) return false;
    value = (int16_t)((hi << 8) | lo);
    return true;
}

bool AD5933::writeBlock(uint8_t startReg, const uint8_t *data, uint8_t len) {
    for (uint8_t i = 0; i < len; i++) {
        if (!writeReg(startReg + i, data[i])) return false;
    }
    return true;
}

bool AD5933::waitStatusBit(uint8_t mask, uint32_t timeoutMs) {
    uint32_t start = millis();
    uint8_t status = 0;
    while (millis() - start < timeoutMs) {
        if (readReg(REG_STATUS, status) && (status & mask)) return true;
        delay(1);
    }
    return false;
}

uint32_t AD5933::freqToCode(double freqHz) const {
    // AD5933 datasheet formula: Code = round(Freq * 2^27 / (MCLK / 4))
    double internalClock = mclk_ / 4.0;
    double code = round((freqHz * 268435456.0) / internalClock); // 2^27 = 268435456
    return (uint32_t)code & 0x0FFFFFFFUL;
}

bool AD5933::begin() {
    // Caller must Wire.begin(sda, scl) with explicit pins before this --
    // see main.cpp. Calling Wire.begin() here (no args) would silently
    // reset the bus to the core's default pins on some ESP32 variants,
    // clobbering whatever pins the rest of the board (MCP23017 expander
    // included) was just configured to use.
    // Reset + select internal clock.
    if (!writeReg(REG_CONTROL_LB, CTRL_RESET_BIT | CTRL_CLOCK_INTERNAL)) return false;
    if (!writeReg(REG_CONTROL_HB, CMD_STANDBY)) return false;
    return true;
}

void AD5933::powerDown() {
    writeReg(REG_CONTROL_HB, CMD_POWER_DOWN);
}

void AD5933::standby() {
    writeReg(REG_CONTROL_HB, CMD_STANDBY);
}

bool AD5933::sweep(double startFreqHz, double incFreqHz, uint16_t numIncrements,
                    uint16_t settlingCycles, Point *out) {
    uint32_t startCode = freqToCode(startFreqHz);
    uint32_t incCode = freqToCode(incFreqHz) - freqToCode(0);

    uint8_t startBytes[3] = {
        (uint8_t)((startCode >> 16) & 0xFF),
        (uint8_t)((startCode >> 8) & 0xFF),
        (uint8_t)(startCode & 0xFF),
    };
    uint8_t incBytes[3] = {
        (uint8_t)((incCode >> 16) & 0xFF),
        (uint8_t)((incCode >> 8) & 0xFF),
        (uint8_t)(incCode & 0xFF),
    };
    uint8_t numBytes[2] = {
        (uint8_t)((numIncrements >> 8) & 0xFF),
        (uint8_t)(numIncrements & 0xFF),
    };
    uint8_t settleBytes[2] = {
        (uint8_t)((settlingCycles >> 8) & 0x07), // top 3 bits reserved for x2/x4 multiplier, see datasheet
        (uint8_t)(settlingCycles & 0xFF),
    };

    if (!writeBlock(REG_START_FREQ, startBytes, 3)) return false;
    if (!writeBlock(REG_FREQ_INC, incBytes, 3)) return false;
    if (!writeBlock(REG_NUM_INC, numBytes, 2)) return false;
    if (!writeBlock(REG_SETTLE, settleBytes, 2)) return false;

    if (!writeReg(REG_CONTROL_HB, CMD_INIT_START_FREQ)) return false;
    delay(2); // allow output to settle before starting the sweep, per datasheet guidance
    if (!writeReg(REG_CONTROL_HB, CMD_START_SWEEP)) return false;

    for (uint16_t i = 0; i <= numIncrements; i++) {
        if (!waitStatusBit(STATUS_DATA_VALID)) return false;

        int16_t real, imag;
        if (!readReg16(REG_REAL, real)) return false;
        if (!readReg16(REG_IMAG, imag)) return false;

        out[i].frequencyHz = startFreqHz + i * incFreqHz;
        out[i].real = real;
        out[i].imag = imag;

        if (i < numIncrements) {
            if (!writeReg(REG_CONTROL_HB, CMD_INCREMENT_FREQ)) return false;
        }
    }

    standby();
    return true;
}

bool AD5933::calibrateGainFactor(double freqHz, double knownResistanceOhm,
                                  double &gainFactorOut, double &phaseOffsetOut) {
    Point p;
    if (!sweep(freqHz, 1.0 /* single point: 0 increments */, 0, 15, &p)) return false;

    double magnitude = sqrt((double)p.real * p.real + (double)p.imag * p.imag);
    if (magnitude <= 0) return false;

    // Gain factor per AD5933 AN-1252: relates raw ADC code magnitude to a
    // known impedance. Admittance form (1/Z) is what most reference
    // designs use because it lets you interpolate gain factor linearly
    // between two calibration resistors if you calibrate at more than one
    // value -- recommended if your segments span a wide impedance range
    // (hand-to-hand vs whole-body diagonal can differ several hundred ohms).
    gainFactorOut = 1.0 / (magnitude * knownResistanceOhm);
    phaseOffsetOut = atan2((double)p.imag, (double)p.real);
    return true;
}
