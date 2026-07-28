# Analysis / companion software

Turns a raw scan payload (what the firmware broadcasts, see
`../firmware/src/main.cpp`) into a body composition estimate, and stores a
history you can trend over time. See `../docs/algorithms.md` for the math.

## Install

```
pip install -r requirements.txt
```

## Usage

```
# Record a scan (payload piped in, or --file path/to/scan.json)
cat scan.json | python -m body_composition.cli record --height 178 --male --tags post_workout

# View the trend (raw + 7-day EMA) for a field
python -m body_composition.cli trend --field body_fat_pct
python -m body_composition.cli trend --field hydration_ratio
```

Data is stored in `~/.body_comp_scale.db` (sqlite) by default; override with
`--db path/to/file.db`.

## Tests

```
pip install pytest
pytest
```

`test_cole.py` generates synthetic data from a known Cole model (including
a depressed arc, alpha=0.8) and checks the circle-fit extraction recovers
the true R0/Rinf — the thing most likely to be subtly wrong in a from-
scratch implementation, so it's the one with the strongest test.
