"""
Generates a pre-recorded 180-second shift replay file (shift_replay.json)
for UE5 Timeline Scrubber playback and verifies predictive lead-time.

Usage:
    python Tools/telemetry/record_shift.py
"""

import json
import os
from telemetry_sim import FactorySimulation

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
OUT_PATH = os.path.join(SCRIPT_DIR, "shift_replay.json")

DURATION_SEC = 180.0
RECORD_HZ = 2.0  # 360 frames — compact, smooth scrubbing, fast load in UE5


def main() -> None:
    sim = FactorySimulation(scenario="demo", seed=42)
    dt = 1.0 / RECORD_HZ
    total_frames = int(DURATION_SEC * RECORD_HZ)
    frames = []

    first_early_warn_t = None
    first_fault_t = None

    for _ in range(total_frames):
        snap = sim.step(dt)
        frames.append(snap)
        m3 = next(m for m in snap["machines"] if m["id"] == "MCH-03")
        if first_early_warn_t is None and m3["anomaly_flag"] and m3["state"] != "FAULT":
            first_early_warn_t = snap["shift_sec"]
        if first_fault_t is None and m3["state"] == "FAULT":
            first_fault_t = snap["shift_sec"]

    data = {
        "version": 1,
        "duration_sec": DURATION_SEC,
        "sample_hz": RECORD_HZ,
        "frame_count": len(frames),
        "frames": frames,
    }

    with open(OUT_PATH, "w", encoding="utf-8") as f:
        json.dump(data, f)

    size_kb = os.path.getsize(OUT_PATH) / 1024.0
    print(f"[SAVED] {OUT_PATH} ({len(frames)} frames, {size_kb:.1f} KB)")
    if first_early_warn_t is not None and first_fault_t is not None:
        lead = first_fault_t - first_early_warn_t
        print(
            f"[ANOMALY DETECTOR CHECK] MCH-03 early warning at t={first_early_warn_t:.1f}s, "
            f"FAULT at t={first_fault_t:.1f}s -> {lead:.1f}s predictive lead time!"
        )
    else:
        print(f"[NOTE] early={first_early_warn_t}, fault={first_fault_t}")


if __name__ == "__main__":
    main()
