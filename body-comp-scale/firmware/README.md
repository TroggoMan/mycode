# Firmware

ESP32-C3 + AD5933 + MCP23017-driven CD74HC4067 mux array + HX711 load cell
firmware. See `../docs/hardware.md` for the wiring this code assumes and
`../docs/algorithms.md` for what happens to this data downstream.

## Build

```
pio run                 # compile
pio run -t upload       # flash
pio device monitor      # view Serial JSON output (also broadcast over BLE)
```

## Before first real use

This firmware has **not** been validated against physical hardware in this
repo (it was written and reviewed for correctness against the AD5933
register map and standard bathroom-scale/BIA reference designs, but no
board was available to flash and test here). Before trusting readings:

1. **Verify register addresses/bit values** in `AD5933.h`/`AD5933.cpp`
   against your AD5933 datasheet revision — the comments flag the specific
   values worth double-checking (temperature register was skipped
   entirely for this reason, since it's unused by this project anyway).
2. **Calibrate.** `main.cpp` ships with all-zero gain factors in
   `CALIBRATION[]` — output will be garbage until you run
   `AD5933::calibrateGainFactor()` against known precision resistors at
   each frequency point and hardcode the results.
3. **Calibrate the scale.** `ScaleWeight::setCalibration()` needs a
   zero-offset + counts-per-kg pair from taring empty and then weighing a
   known mass, same as any HX711 project.
4. **Confirm current safety limits** on your current-source op-amp circuit
   before ever stepping on/holding the electrodes — see the safety note in
   `../docs/hardware.md`.
5. **Check your specific ESP32-C3 board's pinout diagram** against the
   pin assignments at the top of `main.cpp`. "ESP32-C3" covers several
   different board layouts; the defaults there avoid the common strapping
   pins (GPIO2/8/9) and native-USB pins (GPIO18/19), but boards vary.
6. **Confirm the MCP23017 is detected** — `setup()` prints a warning over
   Serial if `mux.begin()` fails to find it at I2C address 0x20 (check
   A0-A2 wiring if you used a different address).
