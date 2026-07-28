# Hardware Design

## Goals

A standard consumer bathroom scale measures impedance foot-to-foot only:
current never travels through the arms or trunk, so "body fat %" on those
scales is mostly a population-average regression on your weight + a single
leg-to-leg impedance number. This design fixes that by adding hand
electrodes (a grip bar) so current actually travels through both arms as
well as both legs, and by sweeping multiple frequencies instead of one, so
we can separate extracellular water (ECW) from total body water (TBW)
instead of just reporting a single blended number.

This is a hobbyist/DIY build, not a medical device. Absolute body-fat-%
numbers from any BIA device (including $3,000 clinical ones) are estimates
built on population regression equations — see `algorithms.md` for the
honesty/accuracy caveats. What this hardware buys you over a consumer scale
is: (1) current actually passes through the segment being measured instead
of being inferred, and (2) multi-frequency data lets you distinguish "I'm
retaining water" from "I lost muscle," which single-frequency consumer
scales structurally cannot do.

## Electrode layout (8 electrodes / octopolar)

Each hand and each foot gets **two** contact points: a distal one (current)
and a proximal one (voltage sense). This is the standard tetrapolar
(4-point Kelvin) arrangement applied per limb, doubled up for four limbs:

| Electrode | Location | Role |
|---|---|---|
| `RA_I` | Right hand grip, finger/fingertip bar | Current source |
| `RA_V` | Right hand grip, palm/heel-of-hand bar | Voltage sense |
| `LA_I` | Left hand grip, finger/fingertip bar | Current source |
| `LA_V` | Left hand grip, palm/heel-of-hand bar | Voltage sense |
| `RL_I` | Right foot pad, toe strip | Current source |
| `RL_V` | Right foot pad, heel strip | Voltage sense |
| `LL_I` | Left foot pad, toe strip | Current source |
| `LL_V` | Left foot pad, heel strip | Voltage sense |

**Handle:** a single vertical or horizontal bar, split into two
electrically-isolated halves (left/right), each half further split into two
conductive strips (finger contact, palm contact). Stainless steel plate or
tape over a 3D-printed/wood core works fine — same material consumer scales
use for foot pads. Keep >2mm gap between the I and V strips on each hand/foot
to avoid contact bridging, and don't use conductive adhesive that can smear
between strips.

**Platform:** four stainless foot pads (RL_I, RL_V, LL_I, LL_V), same
layout logic as the hands, mounted on the load-cell platform (see below).

## Measurement sequence (5 segments, per frequency)

The AD5933 only measures one two-terminal-equivalent (tetrapolar) impedance
at a time, so segments are measured **sequentially** by switching which
electrodes are wired to the current-drive and voltage-sense paths. A full
scan = 5 segment configs × N frequencies (see `algorithms.md` for the
frequency list), taking roughly 2-4 seconds total.

| Segment | I+ | I- | V+ | V- | What it approximates |
|---|---|---|---|---|---|
| `WHOLE_BODY` | RA_I | LL_I | RA_V | LL_V | Right-hand-to-left-foot diagonal — longest path, closest analog to what a hand-to-foot consumer scale reports, but true 4-point sensed |
| `RIGHT_SIDE` | RA_I | RL_I | RA_V | RL_V | Right arm + right half of trunk + right leg |
| `LEFT_SIDE` | LA_I | LL_I | LA_V | LL_V | Left arm + left half of trunk + left leg |
| `RIGHT_ARM` | RA_I | LA_I | RA_V | LA_V | Right arm-dominated path (current crosses the chest) |
| `LEFT_ARM` | LA_I | RA_I | LA_V | RA_V | Left arm-dominated path |

**Important caveat, stated plainly:** isolating a pure single-limb
impedance (no trunk contribution) requires either a hip/torso reference
electrode or the multi-path simultaneous injection + parallel-cylinder
solve that commercial 8-point analyzers (InBody, Tanita) use with
proprietary, unpublished matrices. This design does **not** reproduce that
exactly. `RIGHT_SIDE`/`LEFT_SIDE` include a trunk contribution alongside
the limb. Treat per-limb numbers as directional trend indicators (did my
right-side impedance change week over week) rather than an absolute
"trunk fat %" you'd get from a clinical device — see `algorithms.md` for
how the trunk estimate is derived and its confidence relative to the
whole-body number.

## Electronics architecture

```
                         ESP32 (WROOM-32 or similar)
                         ├── I2C ──> AD5933 impedance converter
                         ├── 16 GPIO ──> 4x CD74HC4067 mux (select lines can be shared,
                         │              4 select bits x1 = 4 pins if muxes share S0-S3;
                         │              use separate pins if you want independent timing)
                         ├── 2 GPIO ──> HX711 (load cell ADC, weight)
                         └── BLE (built in) ──> phone / companion app

  AD5933 support circuit (standard bioimpedance reference design):
    VOUT --> op-amp voltage-to-current converter --> MUX_IPLUS --(electrode)
                                                        MUX_IMINUS --(electrode)-- return path
    electrode --(V sense)-- MUX_VPLUS  --\
    electrode --(V sense)-- MUX_VMINUS --+--> instrumentation amp --> AD5933 VIN
```

- **AD5933**: 1 MSPS, 12-bit impedance converter with on-chip DDS (1kHz -
  100kHz+ practical excitation range once you add the external current
  driver; many bioimpedance builds push it to ~250kHz with a wideband
  op-amp — pick one with sufficient GBW, e.g. AD8606/OPA2277-class).
- **4x CD74HC4067**: 16-channel analog mux/demux, used here as 1-of-8
  selectors (one per role: I+, I-, V+, V-). Only 4 select lines needed if
  all four muxes share select bits and you accept always measuring
  symmetric electrode pairs; use independent select busses (16 GPIO
  total) for full flexibility per the segment table above.
- **HX711 + 4x load cells**: standard bathroom-scale load cell setup
  (4 corners, 50kg cells typical, summed in a wheatstone-bridge-per-corner
  arrangement feeding one HX711, same as any DIY bathroom scale project).
- **Isolation/safety**: opto-isolate the current-drive path (as the
  Hackaday DIY BIA build does) or hard-limit excitation current to
  ≤500µA RMS via the current-source resistor — well under any
  perception/safety threshold, consistent with clinical BIA practice
  (typical clinical BIA devices use 400-800µA). Do not skip this step;
  don't drive higher current "for better SNR."

## Bill of materials (rough, hobbyist-grade)

| Part | Qty | Notes | Approx cost |
|---|---|---|---|
| ESP32 dev board | 1 | Any WROOM-32/S3 board with BLE | $6-10 |
| AD5933 breakout | 1 | Analog Devices eval breakout or clone | $15-25 |
| CD74HC4067 mux | 4 | 16-ch analog mux | $2 ea |
| Instrumentation amp (e.g. AD8226/INA128) | 1 | Voltage-sense front end | $5-10 |
| Precision op-amp (voltage-to-current driver) | 1 | e.g. OPA2277 | $3-6 |
| HX711 load cell amp | 1 | Standard breakout | $2 |
| 50kg load cells | 4 | Bathroom-scale style | $10-15 total |
| Stainless steel foot pads | 2 (split into 4 zones) | Or plate + adhesive copper/steel tape | $5-10 |
| Stainless/steel handle bar stock | 1 (split into 4 zones) | | $5-10 |
| Precision resistors (current-source reference) | few | 0.1% tolerance recommended | $2 |
| Misc: wiring, connectors, enclosure, platform (wood/acrylic) | — | | $20-40 |

Total: roughly **$80-140** depending on sourcing, well under any consumer
segmental scale (Tanita segmental models run $150-300+, and none of them
expose raw data over Bluetooth).

## What's deliberately out of scope for v1

- Optical/pressure-mapping foot positioning (Gemini's suggestion #3) — nice
  precision improvement, but adds a camera/sensor array and CV pipeline;
  not needed to get the core "actually measure arms" win. Worth a v2.
  Consistent foot/hand placement markers (painted outline on the platform,
  fixed handle height) get you most of the benefit for near-zero cost.
- Full simultaneous multi-path current injection matrix (true clinical
  8-point method) — patented territory and requires more current-drive
  channels than a single AD5933 supports economically.
