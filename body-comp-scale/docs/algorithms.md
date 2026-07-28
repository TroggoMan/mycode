# Algorithms

## Accuracy honesty statement (read this first)

Every number this device produces past raw impedance (R, Xc) is the output
of a **population regression equation**. That's true of this DIY build and
of every commercial scale, including $3,000 clinical InBody units — nobody
measures fat mass electrically, they measure impedance and estimate mass
from a formula fit to a reference population (usually DEXA-scanned). The
value this build adds over a consumer scale is:

1. The raw impedance inputs are better (segmental, multi-frequency instead
   of one blended leg-only number), so whatever equation you feed them into
   has better inputs.
2. You can see and swap the equation, and calibrate its constants against
   your own reference measurement (DEXA scan, Bod Pod, or even just a
   consistent starting point), instead of trusting an opaque vendor
   algorithm.
3. You get the raw R/Xc/frequency data logged forever, so if a better
   published equation comes out later you can re-derive historical body
   comp without re-measuring.

Treat single-session absolute numbers as approximate. Treat the trend
(rolling average over weeks) as the useful signal — same as any BIA device.

## Multi-frequency sweep

Sweep each of the 5 segments (see `hardware.md`) across a log-spaced
frequency list from 5kHz to 250kHz. Suggested default (7 points, AD5933
handles this in one hardware sweep per segment via its start/increment/
number-of-increments registers):

```
5 kHz, 10 kHz, 25 kHz, 50 kHz, 100 kHz, 150 kHz, 250 kHz
```

Rationale (standard bioimpedance spectroscopy theory):
- **Low frequency (~5kHz)**: current can't cross intact cell membranes
  (they act as capacitors), so it only travels through extracellular
  fluid → resistance here (extrapolated to 0Hz, "R0") tracks **ECW**.
- **High frequency (~250kHz)**: membrane capacitive reactance drops low
  enough that current passes through both extra- and intracellular fluid →
  resistance here (extrapolated to infinite frequency, "R∞") tracks **TBW**
  (total body water, ECW + ICW).
- 50kHz is the traditional single-frequency point consumer scales use —
  it's a reasonable single compromise point but throws away exactly the
  ECW/ICW separation multi-frequency gives you.

## Cole-Cole extrapolation (R0 / R∞)

At each segment, fit the classic Cole bioimpedance model to the swept
(frequency, R, Xc) points and solve for `R0` (resistance at f→0) and `R∞`
(resistance at f→∞). Implementation: `analysis/body_composition/cole.py`
fits a semicircle to the plotted resistance/reactance locus (Xc vs R at
each frequency should trace an arc) and extrapolates its intersections
with the real (R) axis — the standard graphical/numerical method used in
bioimpedance spectroscopy (BIS) devices. This is more robust to single-
frequency noise than picking R0/R∞ directly off the endpoints.

## Hydration index (ECW/TBW)

```
ECW_index_segment ∝ 1 / R0
TBW_index_segment ∝ 1 / R∞
hydration_ratio    = ECW_index / TBW_index   (relative, unitless — track trend, not absolute %)
```

A rising `hydration_ratio` session-over-session (with body weight roughly
flat) is the "you're retaining fluid / inflamed / high sodium" signal — flag
it in the UI rather than letting it silently move the fat-% estimate, per
Gemini's suggestion. A falling ratio with rising weight is a better sign of
genuine muscle gain (which brings more intracellular water with it) than a
raw weight increase alone.

## Fat-free mass equation (default, swappable)

Default implementation uses the whole-body 50kHz-equivalent R/Xc (from the
Cole fit) in the commonly cited Kyle et al. (2001) generalized BIA
equation:

```
FFM_kg = -4.104 + 0.518 * (height_cm^2 / R_ohm) + 0.231 * weight_kg
                 + 0.130 * Xc_ohm + 4.229 * sex_male(1 or 0)
```

`Body fat % = 100 * (weight_kg - FFM_kg) / weight_kg`

This is a **single-frequency, whole-body, generic-population** equation —
plug in your own validated coefficients (age/ethnicity-specific equations
exist, e.g. Sun et al. 2003) if you have them; the coefficients live in one
place (`analysis/body_composition/equations.py`) specifically so you can
replace them without touching the rest of the pipeline. Do not treat the
shipped constants as clinically validated for any specific population —
they're a reasonable, commonly-cited default and nothing more.

Segmental (per-limb) mass estimates from `RIGHT_ARM`/`LEFT_ARM`/
`RIGHT_SIDE`/`LEFT_SIDE` are reported as **impedance trends**, not
converted to a mass/fat-% number by default — see the caveat in
`hardware.md` about why isolating pure single-limb impedance without a
trunk reference electrode is approximate. If you want per-limb mass
numbers anyway, `equations.py` exposes the raw segmental R/Xc so you can
apply your own segmental equation.

## Rolling averages

Daily readings are noisy (sodium, glycogen, time-of-day, hydration).
`analysis/body_composition/ema.py` implements a standard exponential
moving average:

```
EMA_today = alpha * value_today + (1 - alpha) * EMA_yesterday
```

Default `alpha` corresponds to a ~7-day half-life (`alpha = 1 - 0.5^(1/7)
≈ 0.094`); a `span`-based EMA (pandas-style, `alpha = 2/(span+1)`) is also
exposed for a 14-day option. The companion CLI/app should default to
showing the EMA line, not the raw daily point, exactly as Gemini's rundown
suggested.

## Trend tagging

Each stored measurement (`analysis/body_composition/storage.py`) has an
optional free-text/enum `tags` field (`post_workout`, `high_sodium`,
`rested`, `dehydrated`, `fasted`, etc.), settable at log time. Tags don't
feed back into the model automatically in v1 (that's a real research
project — dynamically adjusting baselines from self-reported tags is
easy to get wrong) — they're stored alongside each reading so you can
filter/annotate the trend chart ("show me only fasted-morning readings")
and visually correlate spikes in `hydration_ratio` with tags. That's a
deliberately simpler, honest v1 versus promising automatic tag-based
baseline adjustment.
