import cmath
import math

from body_composition.cole import fit_cole_r0_rinf

FREQS_HZ = [5000, 10000, 25000, 50000, 100000, 150000, 250000]


def cole_impedance(freq_hz, r0, rinf, tau, alpha):
    w = 2 * math.pi * freq_hz
    return rinf + (r0 - rinf) / (1 + (1j * w * tau) ** alpha)


def test_recovers_r0_and_rinf_from_synthetic_cole_data():
    r0_true, rinf_true = 800.0, 500.0
    tau = 1 / (2 * math.pi * 50000)  # characteristic frequency at 50kHz
    alpha = 0.8

    r_vals, x_vals = [], []
    for f in FREQS_HZ:
        z = cole_impedance(f, r0_true, rinf_true, tau, alpha)
        r_vals.append(z.real)
        x_vals.append(z.imag)  # negative (capacitive) by construction

    fit = fit_cole_r0_rinf(FREQS_HZ, r_vals, x_vals)

    assert math.isclose(fit.r0_ohm, r0_true, abs_tol=1.0)
    assert math.isclose(fit.rinf_ohm, rinf_true, abs_tol=1.0)


def test_alpha_one_is_a_perfect_semicircle():
    r0_true, rinf_true = 1000.0, 400.0
    tau = 1 / (2 * math.pi * 50000)

    r_vals, x_vals = [], []
    for f in FREQS_HZ:
        z = cole_impedance(f, r0_true, rinf_true, tau, 1.0)
        r_vals.append(z.real)
        x_vals.append(z.imag)

    fit = fit_cole_r0_rinf(FREQS_HZ, r_vals, x_vals)

    assert math.isclose(fit.r0_ohm, r0_true, abs_tol=0.5)
    assert math.isclose(fit.rinf_ohm, rinf_true, abs_tol=0.5)
    # alpha=1 Cole locus is centered on the resistance axis.
    assert abs(fit.center[1]) < 1.0
