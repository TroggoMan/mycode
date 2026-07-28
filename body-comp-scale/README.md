# DIY Body Composition Scale

A better body composition scale, built from scratch: real 8-electrode
segmental bioimpedance (hands + feet, not just feet) and multi-frequency
spectroscopy (so you can tell "I'm dehydrated" from "I lost muscle"),
instead of the single foot-to-foot number consumer scales rely on.

## Why

Consumer BIA scales inject current foot-to-foot only — it never crosses
your arms or trunk — so most of what they report as "body fat %" is a
population-average guess, not a measurement of your upper body. This
project fixes the actual measurement (add hand electrodes, sweep
frequencies) rather than trying to out-guess a better regression equation
on the same bad input. See `docs/algorithms.md` for an honest accounting
of what is and isn't a "real measurement" even with better hardware.

## Layout

- **`docs/hardware.md`** — electrode layout, mux wiring, measurement
  sequence, bill of materials (~$80-140 in parts).
- **`docs/algorithms.md`** — Cole-Cole R0/Rinf extraction, ECW/TBW
  hydration index, fat-free-mass equation (cited, swappable), rolling
  averages, trend tagging. Includes accuracy caveats — read this before
  trusting any single-session number.
- **`firmware/`** — ESP32-C3 or classic ESP32 (WROOM-32) + AD5933 +
  MCP23017-driven CD74HC4067 mux array + HX711 load-cell firmware
  (PlatformIO project, both boards from the same source). Broadcasts a
  JSON scan payload over BLE.
- **`analysis/`** — Python companion app: Cole fitting, body composition
  + hydration estimate, sqlite history with tagging, CLI, and a test
  suite (including a synthetic-data test that verifies the Cole fit
  recovers known R0/Rinf).

## Status

This is a fresh build, not a fork of an existing project (see prior
conversation: no open-source project combines DIY hand+foot segmental BIA
hardware with multi-frequency hydration analysis — closest prior art is
openScale/MiScaleBodyComposition for tracking off-the-shelf foot-only
scales, and single-channel AD5933 Arduino projects for DIY BIA hardware).
The firmware and analysis code are written and unit-tested where testable
without physical hardware (the Cole-fit math, the FFM equation, the EMA
smoothing); the AD5933/mux firmware has **not** been flashed to real
hardware here — see `firmware/README.md` for what to verify before your
first real build.

## Build order

1. Read `docs/hardware.md`, source parts, build the platform + handle.
2. Flash `firmware/`, calibrate against known resistors and a known
   weight (see `firmware/README.md`).
3. `pip install -r analysis/requirements.txt`, use `analysis/`'s CLI to
   record scans and view trends (see `analysis/README.md`).

## Disclaimer

Not a medical device. Body-fat/hydration numbers from this (or any BIA
device) are regression estimates, not direct measurements — useful for
trends, not diagnosis. Follow the current-safety notes in
`docs/hardware.md` before building the current-injection circuit.
