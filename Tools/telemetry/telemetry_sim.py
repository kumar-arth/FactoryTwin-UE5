"""
FactoryTwin Live Telemetry Simulator + Local HTTP Control API.

Streams full smart-factory state (4 machines + 4 AGVs + predictive overheat detection)
as JSON over localhost UDP at 10 Hz, while accepting two-way control commands over HTTP.

Endpoints:
  UDP Stream : udp://127.0.0.1:9005   (10 Hz JSON snapshots)
  HTTP API   : http://127.0.0.1:8080
      GET  /health
      GET  /api/latest
      POST /api/control   {"action": "inject_overheat" | "inject_fault" | "clear_fault" | "clear_all" | "pause" | "resume" | "reset", "machine_id": "MCH-03"}

Usage:
  python Tools/telemetry/telemetry_sim.py
  python Tools/telemetry/telemetry_sim.py --scenario normal
  python Tools/telemetry/telemetry_sim.py --no-http
"""

from __future__ import annotations

import argparse
from dataclasses import dataclass, field
import http.server
import json
import math
import random
import socket
import threading
import time
from typing import Any, Dict, List, Optional, Tuple

from anomaly_detector import OverheatAnomalyDetector

UDP_HOST = "127.0.0.1"
UDP_PORT = 9005
HTTP_HOST = "127.0.0.1"
HTTP_PORT = 8080
TICK_HZ = 10

WARN_TEMP_C = 76.0
FAULT_TEMP_C = 88.0


@dataclass
class MachineModel:
    id: str
    name: str
    zone: str
    machine_type: str
    x: float  # cm (matches UE5 world space)
    y: float  # cm
    base_temp_c: float
    base_power_kw: float
    base_throughput_upm: float
    base_vibration_mms: float
    temp_c: float = 0.0
    power_kw: float = 0.0
    throughput_upm: float = 0.0
    vibration_mms: float = 0.0
    heating_fault: bool = False
    hard_fault_override: bool = False
    state: str = "OK"
    anomaly_score: float = 0.0
    temp_slope_cps: float = 0.0
    eta_overheat_sec: float = -1.0
    anomaly_flag: bool = False
    cause: str = "Nominal"

    def __post_init__(self) -> None:
        self.temp_c = self.base_temp_c
        self.power_kw = self.base_power_kw
        self.throughput_upm = self.base_throughput_upm
        self.vibration_mms = self.base_vibration_mms


@dataclass
class AGVModel:
    id: str
    name: str
    cargo: str
    waypoints: List[Tuple[float, float]]
    speed_cmps: float
    segment_idx: int = 0
    progress: float = 0.0
    x: float = 0.0
    y: float = 0.0
    yaw_deg: float = 0.0
    battery_pct: float = 88.0
    load_kg: float = 120.0
    state: str = "MOVING"
    wait_timer: float = 0.0
    charge_timer: float = 0.0
    phase_offset: float = 0.0
    _init_pos: bool = field(default=False, repr=False)

    def __post_init__(self) -> None:
        self.x, self.y = self.waypoints[self.segment_idx]
        self._init_pos = True


class FactorySimulation:
    """Deterministic-friendly factory bay simulation matching UE5 L_FactoryBay coordinates."""

    def __init__(self, scenario: str = "demo", seed: int = 42) -> None:
        self.scenario = scenario
        self.rng = random.Random(seed)
        self.detector = OverheatAnomalyDetector(fault_temp_c=FAULT_TEMP_C)
        self.lock = threading.Lock()
        self.paused = False
        self.reset()

    def reset(self) -> None:
        self.sim_time_sec = 0.0
        self.frame_index = 0
        self.detector.reset()

        # North row machines (Y = +650 cm, evenly spaced across the 36m bay)
        self.machines: List[MachineModel] = [
            MachineModel("MCH-01", "CNC Mill 01", "Machining", "CNC", -1200.0, 650.0, 61.5, 19.5, 14.2, 1.35),
            MachineModel("MCH-02", "Robotic Welder 02", "Welding", "ROBOT", -400.0, 650.0, 64.0, 23.0, 18.5, 1.65),
            MachineModel("MCH-03", "Thermal Press 03", "Forming", "PRESS", 400.0, 650.0, 66.0, 27.5, 11.8, 1.90),
            MachineModel("MCH-04", "Assembly Gantry 04", "Assembly", "GANTRY", 1200.0, 650.0, 58.5, 15.8, 22.0, 1.10),
        ]

        # Closed AGV lanes inside Y = [-300, +280], X = [-1350, +1350]
        outer_loop = [
            (-1250.0, 220.0),
            (1250.0, 220.0),
            (1250.0, -240.0),
            (-1250.0, -240.0),
        ]
        inner_loop = [
            (950.0, -20.0),
            (-950.0, -20.0),
            (-950.0, 220.0),
            (950.0, 220.0),
        ]
        west_loop = [
            (-1320.0, -240.0),
            (-400.0, -240.0),
            (-400.0, 220.0),
            (-1320.0, 220.0),
        ]
        east_loop = [
            (1320.0, 220.0),
            (400.0, 220.0),
            (400.0, -240.0),
            (1320.0, -240.0),
        ]

        self.agvs: List[AGVModel] = [
            AGVModel("AGV-01", "Carrier Alpha", "Stator Housings", outer_loop, 235.0, segment_idx=0, progress=0.12, battery_pct=92.0, load_kg=165.0),
            AGVModel("AGV-02", "Carrier Beta", "Rotor Assemblies", inner_loop, 205.0, segment_idx=1, progress=0.35, battery_pct=78.0, load_kg=140.0),
            AGVModel("AGV-03", "Carrier Gamma", "Pressed Shells", west_loop, 185.0, segment_idx=2, progress=0.50, battery_pct=41.0, load_kg=190.0),
            AGVModel("AGV-04", "Carrier Delta", "QA Totes", east_loop, 215.0, segment_idx=0, progress=0.65, battery_pct=86.0, load_kg=95.0),
        ]

        self._latest_snapshot: Dict[str, Any] = self._build_snapshot()

    def apply_control(self, action: str, machine_id: Optional[str] = None) -> Tuple[bool, str]:
        with self.lock:
            act = (action or "").strip().lower()
            if act == "pause":
                self.paused = True
                return True, "Simulation paused"
            if act == "resume":
                self.paused = False
                return True, "Simulation resumed"
            if act == "reset":
                self.reset()
                return True, "Simulation reset"
            if act == "clear_all":
                for m in self.machines:
                    m.heating_fault = False
                    m.hard_fault_override = False
                    m.temp_c = m.base_temp_c
                    m.vibration_mms = m.base_vibration_mms
                    m.power_kw = m.base_power_kw
                    self.detector.reset(m.id)
                return True, "All faults cleared"

            target = next((m for m in self.machines if m.id == machine_id), None)
            if target is None:
                return False, f"Unknown machine_id: {machine_id}"

            if act == "inject_overheat":
                target.heating_fault = True
                target.hard_fault_override = False
                return True, f"Injected progressive overheat on {target.id}"
            if act == "inject_fault":
                target.heating_fault = True
                target.hard_fault_override = True
                target.temp_c = max(target.temp_c, FAULT_TEMP_C + 2.5)
                target.vibration_mms = target.base_vibration_mms + 3.2
                return True, f"Injected immediate FAULT on {target.id}"
            if act == "clear_fault":
                target.heating_fault = False
                target.hard_fault_override = False
                target.temp_c = target.base_temp_c
                target.vibration_mms = target.base_vibration_mms
                target.power_kw = target.base_power_kw
                self.detector.reset(target.id)
                return True, f"Cleared fault on {target.id}"

            return False, f"Unsupported action: {action}"

    def _apply_demo_schedule(self, t: float) -> None:
        """Creates a clear, repeatable story in demo/replay mode."""
        if self.scenario != "demo":
            return
        # Cycle every 180 seconds so the recorded shift and live demo both tell a crisp story
        cycle_t = t % 180.0
        m3 = self.machines[2]  # Thermal Press 03 — gradual bearing overheat
        m1 = self.machines[0]  # CNC Mill 01 — brief moderate load warning

        # MCH-03 begins drifting up at 42s -> early anomaly ~65s -> FAULT ~96s -> cools at 130s
        if 42.0 <= cycle_t < 130.0:
            m3.heating_fault = True
        elif cycle_t >= 130.0 and not m3.hard_fault_override:
            m3.heating_fault = False

        # Brief mild temperature bump on MCH-01 from 142s to 164s (stays WARN, never faults)
        m1_bump = 12.5 if 142.0 <= cycle_t < 164.0 else 0.0
        m1._demo_bump = m1_bump  # type: ignore[attr-defined]

    def step(self, dt: float) -> Dict[str, Any]:
        with self.lock:
            if self.paused:
                return self._latest_snapshot

            self.sim_time_sec += dt
            t = self.sim_time_sec
            self._apply_demo_schedule(t)

            # Update machines
            for idx, m in enumerate(self.machines):
                demo_bump = getattr(m, "_demo_bump", 0.0)
                wave = 2.2 * math.sin(t * 0.14 + idx * 1.4) + demo_bump

                if m.hard_fault_override:
                    target_temp = 95.5 + 1.2 * math.sin(t * 2.0)
                    target_vib = m.base_vibration_mms + 3.4
                    target_power = m.base_power_kw + 9.2
                    temp_rate = 1.6
                elif m.heating_fault:
                    # Gradual realistic thermal runaway (~0.45 C/s so anomaly detector predicts it well ahead!)
                    target_temp = 94.0
                    target_vib = m.base_vibration_mms + min(3.1, max(0.0, (m.temp_c - m.base_temp_c) * 0.12))
                    target_power = m.base_power_kw + min(8.8, max(0.0, (m.temp_c - m.base_temp_c) * 0.34))
                    temp_rate = 0.016
                else:
                    target_temp = m.base_temp_c + wave
                    target_vib = m.base_vibration_mms + 0.12 * math.sin(t * 0.9 + idx)
                    target_power = m.base_power_kw + 0.30 * wave
                    temp_rate = 0.22

                # First-order thermal lag + small sensor noise
                m.temp_c += (target_temp - m.temp_c) * min(1.0, temp_rate * dt * 2.8)
                m.temp_c += self.rng.uniform(-0.14, 0.14)
                m.vibration_mms += (target_vib - m.vibration_mms) * min(1.0, 0.8 * dt)
                m.vibration_mms = max(0.3, m.vibration_mms + self.rng.uniform(-0.04, 0.04))
                m.power_kw += (target_power - m.power_kw) * min(1.0, 0.9 * dt)
                m.power_kw = max(2.0, m.power_kw + self.rng.uniform(-0.12, 0.12))

                # Predictive anomaly check
                pred = self.detector.update(m.id, t, m.temp_c, m.vibration_mms, m.power_kw)
                m.anomaly_score = pred.score
                m.temp_slope_cps = pred.temp_slope_cps
                m.eta_overheat_sec = pred.eta_overheat_sec
                m.anomaly_flag = pred.is_anomaly
                m.cause = pred.cause

                # State determination: hard thresholds + predictive early warning
                if m.hard_fault_override or m.temp_c >= FAULT_TEMP_C:
                    m.state = "FAULT"
                    m.throughput_upm = max(0.0, m.base_throughput_upm * 0.18 + self.rng.uniform(-0.2, 0.2))
                elif m.temp_c >= WARN_TEMP_C or m.anomaly_flag:
                    m.state = "WARN"
                    m.throughput_upm = max(0.0, m.base_throughput_upm * 0.78 + self.rng.uniform(-0.3, 0.3))
                else:
                    m.state = "OK"
                    m.throughput_upm = max(0.0, m.base_throughput_upm + 0.6 * math.sin(t * 0.35 + idx) + self.rng.uniform(-0.25, 0.25))

            # Update AGVs along their waypoint loops
            for idx, agv in enumerate(self.agvs):
                if agv.charge_timer > 0.0:
                    agv.charge_timer -= dt
                    agv.state = "CHARGING"
                    agv.battery_pct = min(100.0, agv.battery_pct + 2.8 * dt)
                    continue
                if agv.wait_timer > 0.0:
                    agv.wait_timer -= dt
                    agv.state = "WAITING"
                    continue

                p0 = agv.waypoints[agv.segment_idx]
                next_idx = (agv.segment_idx + 1) % len(agv.waypoints)
                p1 = agv.waypoints[next_idx]
                dx = p1[0] - p0[0]
                dy = p1[1] - p0[1]
                seg_len = max(1.0, math.hypot(dx, dy))

                # Slow slightly when low battery or near an overheating machine
                speed = agv.speed_cmps
                m_fault_near = any(
                    m.state == "FAULT" and math.hypot(agv.x - m.x, agv.y - m.y) < 620.0
                    for m in self.machines
                )
                if m_fault_near:
                    speed *= 0.45
                    agv.state = "WARN"
                else:
                    agv.state = "MOVING"

                agv.progress += (speed * dt) / seg_len
                if agv.progress >= 1.0:
                    agv.progress = 0.0
                    agv.segment_idx = next_idx
                    p0 = agv.waypoints[agv.segment_idx]
                    next_idx = (agv.segment_idx + 1) % len(agv.waypoints)
                    p1 = agv.waypoints[next_idx]
                    dx = p1[0] - p0[0]
                    dy = p1[1] - p0[1]
                    # Trigger quick charge pause on low battery at west corner
                    if agv.battery_pct < 32.0 and agv.segment_idx == 3:
                        agv.charge_timer = 7.0
                    elif self.rng.random() < 0.35:
                        agv.wait_timer = 1.6

                agv.x = p0[0] + dx * agv.progress
                agv.y = p0[1] + dy * agv.progress
                agv.yaw_deg = math.degrees(math.atan2(dy, dx))
                agv.battery_pct = max(20.0, agv.battery_pct - 0.14 * dt)

            self.frame_index += 1
            self._latest_snapshot = self._build_snapshot()
            return self._latest_snapshot

    def get_latest(self) -> Dict[str, Any]:
        with self.lock:
            return self._latest_snapshot

    def _build_snapshot(self) -> Dict[str, Any]:
        total_power = sum(m.power_kw for m in self.machines)
        avg_temp = sum(m.temp_c for m in self.machines) / len(self.machines)
        total_upm = sum(m.throughput_upm for m in self.machines)
        fault_count = sum(1 for m in self.machines if m.state == "FAULT")
        warn_count = sum(1 for m in self.machines if m.state == "WARN")
        early_count = sum(1 for m in self.machines if m.anomaly_flag and m.state != "FAULT")

        return {
            "timestamp": round(time.time(), 3),
            "shift_sec": round(self.sim_time_sec, 2),
            "frame_index": self.frame_index,
            "scenario": self.scenario,
            "paused": self.paused,
            "total_power_kw": round(total_power, 2),
            "avg_temp_c": round(avg_temp, 2),
            "total_throughput_upm": round(total_upm, 1),
            "fault_count": fault_count,
            "warn_count": warn_count,
            "early_warning_count": early_count,
            "machines": [
                {
                    "id": m.id,
                    "name": m.name,
                    "zone": m.zone,
                    "type": m.machine_type,
                    "x": round(m.x, 1),
                    "y": round(m.y, 1),
                    "temp_c": round(m.temp_c, 2),
                    "target_temp_c": round(m.base_temp_c, 1),
                    "power_kw": round(m.power_kw, 2),
                    "throughput_upm": round(m.throughput_upm, 2),
                    "vibration_mms": round(m.vibration_mms, 2),
                    "state": m.state,
                    "anomaly_score": round(m.anomaly_score, 3),
                    "temp_slope_cps": round(m.temp_slope_cps, 3),
                    "eta_overheat_sec": round(m.eta_overheat_sec, 1),
                    "anomaly_flag": m.anomaly_flag,
                    "cause": m.cause,
                }
                for m in self.machines
            ],
            "agvs": [
                {
                    "id": a.id,
                    "name": a.name,
                    "cargo": a.cargo,
                    "x": round(a.x, 1),
                    "y": round(a.y, 1),
                    "yaw_deg": round(a.yaw_deg, 1),
                    "speed_mps": round(0.0 if a.state in ("CHARGING", "WAITING") else a.speed_cmps / 100.0, 2),
                    "battery_pct": round(a.battery_pct, 1),
                    "load_kg": round(a.load_kg, 1),
                    "state": a.state,
                    "waypoint_idx": a.segment_idx,
                    "next_waypoint_idx": (a.segment_idx + 1) % len(a.waypoints),
                }
                for a in self.agvs
            ],
        }


def make_http_handler(sim: FactorySimulation):
    class ControlHandler(http.server.BaseHTTPRequestHandler):
        def _send_json(self, code: int, obj: Dict[str, Any]) -> None:
            raw = json.dumps(obj).encode("utf-8")
            self.send_response(code)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(raw)))
            self.send_header("Access-Control-Allow-Origin", "*")
            self.end_headers()
            self.wfile.write(raw)

        def do_GET(self) -> None:
            if self.path == "/health":
                self._send_json(200, {"status": "ok", "scenario": sim.scenario, "paused": sim.paused, "udp_port": UDP_PORT})
            elif self.path == "/api/latest":
                self._send_json(200, sim.get_latest())
            else:
                self._send_json(404, {"error": "not found"})

        def do_POST(self) -> None:
            if self.path != "/api/control":
                self._send_json(404, {"error": "not found"})
                return
            length = int(self.headers.get("Content-Length", "0"))
            raw = self.rfile.read(length) if length > 0 else b"{}"
            try:
                body = json.loads(raw.decode("utf-8"))
            except json.JSONDecodeError:
                self._send_json(400, {"ok": False, "message": "Invalid JSON body"})
                return
            ok, msg = sim.apply_control(body.get("action", ""), body.get("machine_id"))
            self._send_json(200 if ok else 400, {"ok": ok, "message": msg})

        def log_message(self, format: str, *args: Any) -> None:
            # Keep stdout clean for live telemetry summary
            return

    return ControlHandler


def main() -> None:
    parser = argparse.ArgumentParser(description="FactoryTwin UDP Telemetry Simulator + HTTP Control API")
    parser.add_argument("--host", default=UDP_HOST)
    parser.add_argument("--port", type=int, default=UDP_PORT)
    parser.add_argument("--http-port", type=int, default=HTTP_PORT)
    parser.add_argument("--hz", type=float, default=TICK_HZ)
    parser.add_argument("--scenario", choices=["demo", "normal"], default="demo")
    parser.add_argument("--no-http", action="store_true")
    parser.add_argument("--quiet", action="store_true")
    args = parser.parse_args()

    sim = FactorySimulation(scenario=args.scenario)
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)

    httpd = None
    if not args.no_http:
        httpd = http.server.ThreadingHTTPServer((HTTP_HOST, args.http_port), make_http_handler(sim))
        t_http = threading.Thread(target=httpd.serve_forever, daemon=True)
        t_http.start()

    print(f"FactoryTwin Telemetry Simulator running")
    print(f"  UDP stream : udp://{args.host}:{args.port} @ {args.hz:.1f} Hz (scenario={args.scenario})")
    if httpd:
        print(f"  HTTP API   : http://{HTTP_HOST}:{args.http_port}/api/control")
    print("Press Ctrl+C to stop.\n")

    interval = 1.0 / max(1.0, args.hz)
    next_tick = time.monotonic()
    last_print = 0.0

    try:
        while True:
            snap = sim.step(interval)
            payload = json.dumps(snap).encode("utf-8")
            sock.sendto(payload, (args.host, args.port))

            now = time.monotonic()
            if not args.quiet and (now - last_print) >= 1.0:
                states = " | ".join(f"{m['id']}:{m['temp_c']:4.1f}C({m['state']})" for m in snap["machines"])
                print(
                    f"[t={snap['shift_sec']:6.1f}s] {states} | "
                    f"Faults={snap['fault_count']} Early={snap['early_warning_count']} "
                    f"P={snap['total_power_kw']:5.1f}kW"
                )
                last_print = now

            next_tick += interval
            sleep_for = next_tick - time.monotonic()
            if sleep_for > 0:
                time.sleep(sleep_for)
            else:
                next_tick = time.monotonic()
    except KeyboardInterrupt:
        print("\nSimulator stopped.")
    finally:
        if httpd:
            httpd.shutdown()
        sock.close()


if __name__ == "__main__":
    main()
