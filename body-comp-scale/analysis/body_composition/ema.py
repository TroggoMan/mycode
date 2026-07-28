"""Exponential moving average smoothing for noisy daily readings.

See docs/algorithms.md: the companion app/CLI should default to showing
this instead of raw daily values.
"""
from __future__ import annotations

from typing import Iterable, List, Optional


def alpha_for_half_life(half_life_days: float) -> float:
    """alpha such that a value's weight halves after half_life_days samples."""
    return 1 - 0.5 ** (1 / half_life_days)


def alpha_for_span(span_days: float) -> float:
    """pandas-style span-based alpha (2 / (span + 1))."""
    return 2 / (span_days + 1)


DEFAULT_ALPHA_7_DAY = alpha_for_half_life(7)


class ExponentialMovingAverage:
    def __init__(self, alpha: float = DEFAULT_ALPHA_7_DAY):
        if not 0 < alpha <= 1:
            raise ValueError("alpha must be in (0, 1]")
        self.alpha = alpha
        self._value: Optional[float] = None

    def update(self, value: float) -> float:
        if self._value is None:
            self._value = value
        else:
            self._value = self.alpha * value + (1 - self.alpha) * self._value
        return self._value

    @property
    def value(self) -> Optional[float]:
        return self._value


def ema_series(values: Iterable[float], alpha: float = DEFAULT_ALPHA_7_DAY) -> List[float]:
    ema = ExponentialMovingAverage(alpha)
    return [ema.update(v) for v in values]
