# Firmware

ESP32-C3 or classic ESP32 (WROOM-32) + AD5933 + MCP23017-driven
CD74HC4067 mux array + HX711 load cell firmware — same source, two
PlatformIO environments. See `../docs/hardware.md` for the wiring this
code assumes and `../docs/algorithms.md` for what happens to this data
downstream.

## Build

```
pio run -e esp32-c3-devkitm-1   # compile for ESP32-C3
pio run -e esp32dev             # compile for classic ESP32 (WROOM-32)
pio run -e <env> -t upload      # flash
pio device monitor              # view Serial JSON output (also broadcast over BLE)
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
5. **Check your specific board's pinout diagram** against the pin
   assignments at the top of `main.cpp` (`BOARD_ESP32_C3`/
   `BOARD_ESP32_WROOM32` blocks). "ESP32-C3" in particular covers several
   different board layouts; the C3 defaults avoid the common strapping
   pins (GPIO2/8/9) and native-USB pins (GPIO18/19), but boards vary.
6. **Confirm the MCP23017 is detected** — `setup()` prints a warning over
   Serial if `mux.begin()` fails to find it at I2C address 0x20 (check
   A0-A2 wiring if you used a different address).
