// Electrode identities and the 5-segment measurement sequence.
// See docs/hardware.md for the physical layout these map to.
#pragma once
#include <Arduino.h>

enum Electrode : uint8_t {
    RA_I = 0, // right hand, current (finger contact)
    RA_V = 1, // right hand, voltage sense (palm contact)
    LA_I = 2, // left hand, current
    LA_V = 3, // left hand, voltage sense
    RL_I = 4, // right foot, current (toe contact)
    RL_V = 5, // right foot, voltage sense (heel contact)
    LL_I = 6, // left foot, current
    LL_V = 7, // left foot, voltage sense
    ELECTRODE_COUNT = 8,
};

struct SegmentConfig {
    const char *name;
    Electrode iPlus;
    Electrode iMinus;
    Electrode vPlus;
    Electrode vMinus;
};

// Order matters only for total scan time; whole body first gives you a
// usable reading fastest if the scan is interrupted.
static const SegmentConfig SEGMENTS[] = {
    {"WHOLE_BODY", RA_I, LL_I, RA_V, LL_V},
    {"RIGHT_SIDE", RA_I, RL_I, RA_V, RL_V},
    {"LEFT_SIDE",  LA_I, LL_I, LA_V, LL_V},
    {"RIGHT_ARM",  RA_I, LA_I, RA_V, LA_V},
    {"LEFT_ARM",   LA_I, RA_I, LA_V, RA_V},
};
static const uint8_t SEGMENT_COUNT = sizeof(SEGMENTS) / sizeof(SEGMENTS[0]);

// Default sweep points: 5kHz - 250kHz, log-ish spacing (see docs/algorithms.md).
static const double FREQ_POINTS_HZ[] = {
    5000, 10000, 25000, 50000, 100000, 150000, 250000,
};
static const uint8_t FREQ_POINT_COUNT = sizeof(FREQ_POINTS_HZ) / sizeof(FREQ_POINTS_HZ[0]);
