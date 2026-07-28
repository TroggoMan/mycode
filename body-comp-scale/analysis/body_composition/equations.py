"""Body composition + hydration estimates from Cole-fit impedance values.

See docs/algorithms.md for the accuracy caveats -- these are population
regression equations, not direct physical measurements. Coefficients are
named constants specifically so you can swap in a validated equation for
your own population without touching the surrounding pipeline.
"""
from __future__ import annotations

from dataclasses import dataclass
from typing import Optional


# Kyle et al. (2001) generalized single-frequency BIA equation.
# FFM_kg = a0 + a1*(height_cm^2 / R_ohm) + a2*weight_kg + a3*Xc_ohm + a4*sex
# Replace with a population-specific equation if you have one validated
# against a reference method (DEXA, Bod Pod) for your demographic.
KYLE_A0 = -4.104
KYLE_A1 = 0.518
KYLE_A2 = 0.231
KYLE_A3 = 0.130
KYLE_A4_MALE = 4.229
KYLE_A4_FEMALE = 0.0


@dataclass
class BodyCompEstimate:
    ffm_kg: float
    fat_mass_kg: float
    body_fat_pct: float
    ecw_index: float
    tbw_index: float
    hydration_ratio: float  # ecw_index / tbw_index -- track trend, not absolute


def estimate_ffm_kg(height_cm: float, weight_kg: float, r_ohm: float, xc_ohm: float,
                     is_male: bool) -> float:
    sex_term = KYLE_A4_MALE if is_male else KYLE_A4_FEMALE
    return (
        KYLE_A0
        + KYLE_A1 * (height_cm ** 2 / r_ohm)
        + KYLE_A2 * weight_kg
        + KYLE_A3 * xc_ohm
        + sex_term
    )


def hydration_indices(r0_ohm: float, rinf_ohm: float) -> tuple:
    """Returns (ecw_index, tbw_index, hydration_ratio).

    These are relative indices (inversely proportional to resistance per
    Hanai mixture theory), not liters of water -- useful for session-over-
    session trend comparison, not as an absolute volume without further
    calibration (which needs anthropometric constants beyond this
    project's scope -- see docs/algorithms.md).
    """
    if r0_ohm <= 0 or rinf_ohm <= 0:
        raise ValueError("r0/rinf must be positive")
    ecw_index = 1.0 / r0_ohm
    tbw_index = 1.0 / rinf_ohm
    return ecw_index, tbw_index, ecw_index / tbw_index


def estimate_body_composition(height_cm: float, weight_kg: float, is_male: bool,
                               r0_ohm: float, rinf_ohm: float,
                               xc_ohm: Optional[float] = None) -> BodyCompEstimate:
    """Whole-body estimate from the WHOLE_BODY segment's Cole fit.

    xc_ohm defaults to 0 if not supplied (Kyle's equation wants a
    reactance at the equation's characteristic frequency, not R0/Rinf
    directly; pass the measured Xc at ~50kHz for the closest match to how
    Kyle's coefficients were derived).
    """
    xc = xc_ohm if xc_ohm is not None else 0.0
    ffm = estimate_ffm_kg(height_cm, weight_kg, rinf_ohm, xc, is_male)
    ffm = max(0.0, min(ffm, weight_kg))  # clamp to physically sane range
    fat_mass = weight_kg - ffm
    body_fat_pct = 100.0 * fat_mass / weight_kg if weight_kg > 0 else 0.0

    ecw_index, tbw_index, hydration_ratio = hydration_indices(r0_ohm, rinf_ohm)

    return BodyCompEstimate(
        ffm_kg=ffm,
        fat_mass_kg=fat_mass,
        body_fat_pct=body_fat_pct,
        ecw_index=ecw_index,
        tbw_index=tbw_index,
        hydration_ratio=hydration_ratio,
    )
