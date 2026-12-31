"""
Lightweight, zero-dependency predictive overheat detector for FactoryTwin.

How it works (3 simple statistical ideas — easy to explain in interviews):
1. EWMA Baseline: Tracks each machine's "normal" temperature, vibration, and power.
2. Rolling Slope (dT/dt): Uses linear regression over the last N samples to measure
   how fast temperature is climbing (deg C per second).
3. Composite Z-Score + ETA: Combines deviations in temp, vibration, and power into
   a 0..1 anomaly score. When temp is climbing rapidly, estimates Time-to-Overheat
   (seconds before crossing FAULT_TEMP_C) and raises an early warning BEFORE fault.
"""

from collections import deque
from dataclasses import dataclass, field
import math
from typing import Deque, Dict, Tuple


@dataclass
class AnomalyResult:
    score: float            # 0.0 (normal) to 1.0 (severe anomaly)
    is_anomaly: bool        # True when early warning triggers
    temp_slope_cps: float   # deg C per second
    eta_overheat_sec: float # -1.0 if not trending toward overheat
    cause: str              # Short human-readable explanation


@dataclass
class _MachineTracker:
    ewma_temp: float = 0.0
    ewma_var_temp: float = 1.0
    ewma_vib: float = 0.0
    ewma_var_vib: float = 0.04
    ewma_power: float = 0.0
    ewma_var_power: float = 1.0
    initialized: bool = False
    samples: int = 0
    history: Deque[Tuple[float, float]] = field(default_factory=lambda: deque(maxlen=40))


class OverheatAnomalyDetector:
    """Online predictive detector tuned for 2 Hz to 10 Hz machine telemetry."""

    def __init__(
        self,
        fault_temp_c: float = 88.0,
        ewma_alpha: float = 0.025,
        anomaly_threshold: float = 0.58,
        min_slope_cps: float = 0.12,
        window_size: int = 40,
    ) -> None:
        self.fault_temp_c = fault_temp_c
        self.alpha = ewma_alpha
        self.anomaly_threshold = anomaly_threshold
        self.min_slope_cps = min_slope_cps
        self.window_size = window_size
        self._trackers: Dict[str, _MachineTracker] = {}

    def reset(self, machine_id: str | None = None) -> None:
        if machine_id is None:
            self._trackers.clear()
        else:
            self._trackers.pop(machine_id, None)

    @staticmethod
    def _compute_slope(history: Deque[Tuple[float, float]]) -> float:
        """Ordinary Least Squares (OLS) slope of temperature vs time."""
        n = len(history)
        if n < 8:
            return 0.0
        t0 = history[0][0]
        xs = [p[0] - t0 for p in history]
        ys = [p[1] for p in history]
        dt_span = xs[-1] - xs[0]
        if dt_span < 1.0:
            return 0.0

        mx = sum(xs) / n
        my = sum(ys) / n
        num = sum((x - mx) * (y - my) for x, y in zip(xs, ys))
        den = sum((x - mx) ** 2 for x in xs)
        if den <= 1e-6:
            return 0.0
        return num / den

    def update(
        self,
        machine_id: str,
        sim_time_sec: float,
        temp_c: float,
        vibration_mms: float,
        power_kw: float,
    ) -> AnomalyResult:
        tr = self._trackers.get(machine_id)
        if tr is None:
            tr = _MachineTracker(history=deque(maxlen=self.window_size))
            self._trackers[machine_id] = tr

        if not tr.initialized:
            tr.ewma_temp = temp_c
            tr.ewma_vib = vibration_mms
            tr.ewma_power = power_kw
            tr.ewma_var_temp = 2.0
            tr.ewma_var_vib = 0.06
            tr.ewma_var_power = 1.5
            tr.initialized = True

        tr.history.append((sim_time_sec, temp_c))
        tr.samples += 1

        # Compute z-scores BEFORE updating baseline so sudden drift stands out cleanly
        std_temp = max(math.sqrt(tr.ewma_var_temp), 1.0)
        std_vib = max(math.sqrt(tr.ewma_var_vib), 0.18)
        std_power = max(math.sqrt(tr.ewma_var_power), 0.9)

        z_temp = max(0.0, (temp_c - tr.ewma_temp) / std_temp)
        z_vib = max(0.0, (vibration_mms - tr.ewma_vib) / std_vib)
        z_power = max(0.0, (power_kw - tr.ewma_power) / std_power)

        slope = self._compute_slope(tr.history)

        # Predict ETA to hard overheat fault threshold when rising steadily
        eta = -1.0
        if temp_c < self.fault_temp_c and slope >= self.min_slope_cps:
            eta = (self.fault_temp_c - temp_c) / slope
            if eta > 120.0:
                eta = -1.0

        # Weighted anomaly energy combining upward drift + slope urgency
        slope_boost = max(0.0, (slope - 0.08) / 0.35)
        dist_sq = (
            1.15 * (z_temp ** 2)
            + 0.70 * (z_vib ** 2)
            + 0.45 * (z_power ** 2)
            + 1.60 * (slope_boost ** 2)
        )
        raw_score = 1.0 - math.exp(-dist_sq / 14.0)
        score = max(0.0, min(1.0, raw_score))

        # Only adapt the baseline slowly during normal operation so faults don't poison it
        if score < self.anomaly_threshold:
            a = self.alpha
            dt = temp_c - tr.ewma_temp
            dv = vibration_mms - tr.ewma_vib
            dp = power_kw - tr.ewma_power
            tr.ewma_temp += a * dt
            tr.ewma_vib += a * dv
            tr.ewma_power += a * dp
            tr.ewma_var_temp = (1.0 - a) * (tr.ewma_var_temp + a * dt * dt)
            tr.ewma_var_vib = (1.0 - a) * (tr.ewma_var_vib + a * dv * dv)
            tr.ewma_var_power = (1.0 - a) * (tr.ewma_var_power + a * dp * dp)

        # Warm-up suppression (first 6 samples establish stable baseline)
        if tr.samples < 6:
            return AnomalyResult(0.0, False, 0.0, -1.0, "Nominal")

        # Determine anomaly flag and clear root-cause explanation
        is_early_eta = 0.0 < eta <= 40.0
        is_anomaly = (score >= self.anomaly_threshold) or is_early_eta

        cause = "Nominal"
        if temp_c >= self.fault_temp_c:
            cause = "Overheat Fault Threshold Exceeded"
        elif is_early_eta:
            cause = f"Predicted Overheat ({slope:+.2f} C/s, ETA ~{int(round(eta))}s)"
        elif is_anomaly:
            drivers = []
            if z_temp >= 2.2:
                drivers.append("temp drift")
            if z_vib >= 2.2:
                drivers.append("vibration spike")
            if z_power >= 2.2:
                drivers.append("power draw")
            cause = "Early Anomaly: " + (", ".join(drivers) if drivers else "sensor trend")

        return AnomalyResult(
            score=round(score, 3),
            is_anomaly=is_anomaly,
            temp_slope_cps=round(slope, 3),
            eta_overheat_sec=round(eta, 1) if eta > 0 else -1.0,
            cause=cause,
        )
