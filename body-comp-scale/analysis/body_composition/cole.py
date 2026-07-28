"""Cole-Cole R0/Rinf extraction via impedance-locus circle fitting.

Bioimpedance tissue response follows (approximately) the Cole model:

    Z(w) = Rinf + (R0 - Rinf) / (1 + (j*w*tau)**alpha)

Plotted as reactance (-X) vs resistance (R) across frequency, this traces
a circular arc (a full semicircle when alpha=1, a depressed arc otherwise)
whose intersections with the resistance axis are R0 (low-frequency limit)
and Rinf (high-frequency limit). Fitting a circle to the swept points and
reading off its x-axis intercepts is the standard, numerically simple way
to get R0/Rinf without a full nonlinear Cole fit -- see docs/algorithms.md.
"""
from __future__ import annotations

from dataclasses import dataclass
from typing import Sequence

import numpy as np


@dataclass
class ColeFitResult:
    r0_ohm: float
    rinf_ohm: float
    center: tuple
    radius: float


def fit_cole_r0_rinf(frequencies_hz: Sequence[float], r_ohm: Sequence[float],
                      x_ohm: Sequence[float]) -> ColeFitResult:
    """Fit a circle to the (R, -X) impedance locus and return R0/Rinf.

    x_ohm is signed reactance (negative for the capacitive tissue response);
    it's negated internally so the arc sits above the R axis, matching the
    conventional Cole-Cole plot orientation.
    """
    r = np.asarray(r_ohm, dtype=float)
    neg_x = -np.asarray(x_ohm, dtype=float)

    if r.size < 3:
        raise ValueError("need at least 3 frequency points to fit a circle")

    # Algebraic (Kasa) circle fit: x^2 + y^2 + D*x + E*y + F = 0
    A = np.column_stack([r, neg_x, np.ones_like(r)])
    b = -(r**2 + neg_x**2)
    D, E, F = np.linalg.lstsq(A, b, rcond=None)[0]

    center_x = -D / 2.0
    center_y = -E / 2.0
    radius_sq = center_x**2 + center_y**2 - F
    if radius_sq <= 0:
        raise ValueError("degenerate circle fit (points nearly collinear) -- check input data")
    radius = float(np.sqrt(radius_sq))

    # Intersections of the fitted circle with the R axis (y=0):
    # x^2 + D*x + F = 0
    disc = D**2 - 4 * F
    if disc < 0:
        raise ValueError("fitted circle does not cross the resistance axis -- check input data")
    sqrt_disc = np.sqrt(disc)
    root_low = (-D - sqrt_disc) / 2.0
    root_high = (-D + sqrt_disc) / 2.0

    r0 = float(max(root_low, root_high))   # R0 > Rinf for biological tissue (see module docstring)
    rinf = float(min(root_low, root_high))

    return ColeFitResult(r0_ohm=r0, rinf_ohm=rinf, center=(center_x, center_y), radius=radius)
