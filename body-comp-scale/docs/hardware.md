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

Target MCU: **ESP32-C3 or classic ESP32 (WROOM-32)** — the firmware
supports both from the same source (`pio run -e esp32-c3-devkitm-1` or
`pio run -e esp32dev`, see `firmware/platformio.ini`). Mux control runs
through a single **MCP23017 I2C GPIO expander** instead of direct
microcontroller pins, which drops the MCU's own pin budget to 5 total
(I2C x2, HX711 x2, trigger button x1) regardless of board. That's what
makes a C3 board work at all — a C3 has far fewer usable GPIO than a
WROOM-32 (typically ~11-13 usable pins once you exclude strapping/USB
pins, versus the 16+ direct GPIO the four mux select buses would
otherwise need) — and it's a minor but real simplification on a
WROOM-32 too (fewer wires, one less thing to route). Only the specific
GPIO numbers assigned to I2C/HX711/button differ between the two boards
(see the `BOARD_ESP32_C3`/`BOARD_ESP32_WROOM32` blocks in
`firmware/src/main.cpp`); everything else in this doc applies to both.

```
                         ESP32-C3 or ESP32 (WROOM-32)
                         ├── I2C (2 pins, shared bus) ──> AD5933 impedance converter (addr 0x0D)
                         │                            └─> MCP23017 GPIO expander (addr 0x20)
                         │                                  └─> 16 pins ──> 4x CD74HC4067 mux
                         │                                       select lines (4 bits each:
                         │                                       I+, I-, V+, V-)
                         ├── 2 GPIO ──> HX711 (load cell ADC, weight)
                         ├── 1 GPIO ──> trigger button
                         └── BLE (built in) ──> phone / companion app

  AD5933 support circuit (standard bioimpedance reference design):
    VOUT --> op-amp voltage-to-current converter --> MUX_IPLUS --(electrode)
                                                        MUX_IMINUS --(electrode)-- return path
    electrode --(V sense)-- MUX_VPLUS  --\
    electrode --(V sense)-- MUX_VMINUS --+--> instrumentation amp --> AD5933 VIN
```

"ESP32-C3" covers many board layouts (DevKitM-1, "SuperMini", assorted
clones) with different pinout diagrams — `firmware/src/main.cpp` picks a
conservative default pin set (avoiding GPIO2/8/9 strapping pins and
GPIO18/19 native-USB pins) but confirm against your specific board's
pinout before wiring.

- **AD5933**: 1 MSPS, 12-bit impedance converter with on-chip DDS (1kHz -
  100kHz+ practical excitation range once you add the external current
  driver; many bioimpedance builds push it to ~250kHz with a wideband
  op-amp — pick one with sufficient GBW, e.g. AD8606/OPA2277-class).
- **MCP23017**: 16-bit I2C GPIO expander (addr 0x20 with A0-A2 tied low),
  shares the I2C bus with the AD5933 (different address, no conflict).
  Drives all four mux select buses — see `firmware/src/Multiplexer.h` for
  the exact pin-to-role mapping.
- **4x CD74HC4067**: 16-channel analog mux/demux, used here as 1-of-8
  selectors (one per role: I+, I-, V+, V-), each fully independently
  addressable via the expander so any segment in the table above can be
  applied in one shot. Tie each mux's active-low EN pin directly to GND
  (always enabled) — no expander/MCU pin needed for that.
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
| ESP32-C3 dev board | 1 | Any board with BLE | $4-8 |
| AD5933 breakout | 1 | Hobbyist clone breakout (AliExpress/eBay) or bare IC (see Sourcing below) | $15-25 |
| MCP23017 I2C GPIO expander | 1 | Breakout board, drives all 4 mux select buses | $2-4 |
| CD74HC4067 mux | 4 | 16-ch analog mux | $2 ea |
| Instrumentation amp (e.g. AD8226/INA128/AD620) | 1 | Voltage-sense front end | $5-10 |
| Precision op-amp (voltage-to-current driver) | 1 | e.g. OPA2277 | $3-6 |
| HX711 load cell amp | 1 | Standard breakout | $2 |
| 50kg load cells | 4 | Bathroom-scale style | $10-15 total |
| Stainless steel foot pads | 2 (split into 4 zones) | Or plate + adhesive copper/steel tape | $5-10 |
| Stainless/steel handle bar stock | 1 (split into 4 zones) | | $5-10 |
| Precision resistors (current-source reference) | few | 0.1% tolerance recommended (1% is workable — measure actual value with a multimeter and calibrate against that, not the nominal value) | $2 |
| Misc: wiring, connectors, enclosure, platform (wood/acrylic) | — | | $20-40 |

Total: roughly **$80-140** depending on sourcing, well under any consumer
segmental scale (Tanita segmental models run $150-300+, and none of them
expose raw data over Bluetooth).

## Sourcing (South Africa)

Correction to an earlier claim in this doc: the AD5933 is **not** EOL —
the bare IC (AD5933YRSZ) is in production and stocked at normal
distributors (e.g. LCSC, DigiKey, Mouser, ~$15). What's actually true is
narrower: no local South African electronics retailer stocks a ready
breakout board for it, so that one part has to come from an AliExpress/
eBay hobbyist clone module (search "AD5933 Impedance Converter Network
Analyzer Module") — budget 2-4 weeks shipping and order it first, since
it's the long pole. Analog Devices' own EVAL-AD5933EBZ exists but costs
far more than a clone module.

Everything else in the BOM is stocked locally at **Micro Robotics**
(robotics.org.za), a Centurion/Stellenbosch-based Arduino/robotics
importer:

| Part | Link |
|---|---|
| MCP23017 I2C GPIO expander | [Adafruit breakout (AF5346)](https://www.robotics.org.za/AF5346) or [DIP version](https://www.robotics.org.za/MCP23017-DIP) |
| CD74HC4067 mux ×4 | [CD74HC4067-MOD](https://www.robotics.org.za/CD74HC4067-MOD) |
| HX711 load cell amp | [HX711-MOD](https://www.robotics.org.za/HX711-MOD) |
| Load cells ×4 | [MSO050KLC](https://www.robotics.org.za/MSO050KLC) — 50kg, same type used in digital bathroom scales |
| Instrumentation amp | [AD620-DIP](https://www.robotics.org.za/AD620-DIP) — substituted for the AD8226/INA128 above; functionally equivalent for this role (single external resistor sets gain), DIP is easy to hand-solder/breadboard |
| Resistor kit (calibration references) | [RES-300-KIT](https://www.robotics.org.za/RES-300-KIT) — 1% tolerance |

Precision op-amp (OPA2277/TL072-class, for the current-source driver)
wasn't confirmed in stock at Micro Robotics — check RS Components South
Africa (za.rs-online.com) directly, or fold it into the same AliExpress/
eBay order as the AD5933.

**On a custom PCB instead of breakout boards:** since AD5933 is confirmed
on LCSC, a JLCPCB/PCBWay assembly run using bare chips would genuinely
undercut this BOM's total (each breakout board here carries its own
PCB+connector markup over the bare-chip price). That's a legitimate v2
once the design has been validated on breadboarded breakout boards —
committing to a fabricated PCB before bench-testing each stage (AD5933
over I2C, mux switching, HX711 weight, BLE) turns any wiring mistake into
a multi-week refab-and-reship cycle instead of moving a jumper wire.

## Alternative chip: AD5940/AD5941 (not used here, noted for v2)

Analog Devices' actual purpose-built successor for this application is
the AD5940/AD5941 electrochemical/bioimpedance analog front-end: wider
frequency range (1Hz-200kHz) and — notably — direct 4-electrode
measurement without the external current-source op-amp + instrumentation
amp this design needs, which would eliminate a whole analog stage. It's
not used here because the trade-offs are real: SPI-configured with a much
larger register set (closer to a small DSP than a simple impedance chip),
no cheap hobbyist breakout exists (only the official ADI eval kit, priced
well above an AD5933 clone module), and the `AD5933.h`/`AD5933.cpp`
driver in this repo would need a full rewrite since the register
interfaces aren't compatible. Worth revisiting once the AD5933 version is
proven and if the external analog frontend becomes the accuracy
bottleneck.

## What's deliberately out of scope for v1

- Optical/pressure-mapping foot positioning (Gemini's suggestion #3) — nice
  precision improvement, but adds a camera/sensor array and CV pipeline;
  not needed to get the core "actually measure arms" win. Worth a v2.
  Consistent foot/hand placement markers (painted outline on the platform,
  fixed handle height) get you most of the benefit for near-zero cost.
- Full simultaneous multi-path current injection matrix (true clinical
  8-point method) — patented territory and requires more current-drive
  channels than a single AD5933 supports economically.
