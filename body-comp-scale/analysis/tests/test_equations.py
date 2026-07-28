import math

from body_composition.equations import estimate_ffm_kg, hydration_indices, estimate_body_composition


def test_kyle_ffm_matches_hand_calculation():
    ffm = estimate_ffm_kg(height_cm=170, weight_kg=70, r_ohm=500, xc_ohm=50, is_male=True)
    # -4.104 + 0.518*(170^2/500) + 0.231*70 + 0.130*50 + 4.229
    expected = -4.104 + 0.518 * (170 ** 2 / 500) + 0.231 * 70 + 0.130 * 50 + 4.229
    assert math.isclose(ffm, expected, rel_tol=1e-9)


def test_female_omits_sex_offset():
    ffm_male = estimate_ffm_kg(170, 70, 500, 50, is_male=True)
    ffm_female = estimate_ffm_kg(170, 70, 500, 50, is_male=False)
    assert math.isclose(ffm_male - ffm_female, 4.229, rel_tol=1e-9)


def test_hydration_indices():
    ecw, tbw, ratio = hydration_indices(r0_ohm=800, rinf_ohm=500)
    assert math.isclose(ecw, 1 / 800)
    assert math.isclose(tbw, 1 / 500)
    assert math.isclose(ratio, (1 / 800) / (1 / 500))
    # R0 > Rinf for tissue -> TBW index should exceed ECW index (more water pathways at high freq).
    assert tbw > ecw


def test_estimate_body_composition_clamps_to_sane_range():
    # Pathological input (very low R) shouldn't produce FFM > weight or negative fat mass silently.
    estimate = estimate_body_composition(
        height_cm=170, weight_kg=70, is_male=True, r0_ohm=800, rinf_ohm=1, xc_ohm=50,
    )
    assert 0 <= estimate.ffm_kg <= 70
    assert 0 <= estimate.body_fat_pct <= 100
