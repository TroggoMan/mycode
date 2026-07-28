from body_composition.ema import ExponentialMovingAverage, ema_series, alpha_for_half_life


def test_ema_matches_manual_calculation():
    ema = ExponentialMovingAverage(alpha=0.5)
    assert ema.update(10) == 10
    assert ema.update(20) == 15  # 0.5*20 + 0.5*10
    assert ema.update(0) == 7.5  # 0.5*0 + 0.5*15


def test_ema_series_matches_stepwise_updates():
    values = [10, 20, 0, 30]
    series = ema_series(values, alpha=0.5)
    assert series == [10, 15, 7.5, 18.75]


def test_alpha_for_half_life_is_between_zero_and_one():
    alpha = alpha_for_half_life(7)
    assert 0 < alpha < 1
    # after `half_life` applications, weight on the original EMA value should be ~0.5
    ema = ExponentialMovingAverage(alpha=alpha)
    ema.update(100)
    for _ in range(7):
        ema.update(100)  # constant input keeps value at 100 regardless, so instead check decay directly
    remaining_weight = (1 - alpha) ** 7
    assert abs(remaining_weight - 0.5) < 0.01
