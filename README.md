# FactoryTwin — Smart Factory Digital Twin (UE 5.9 C++ · Python · Slate)

A real-time **Smart Factory / Warehouse Digital Twin** built with **Unreal Engine 5.9 (pure C++ + Slate)** and a **zero-dependency Python telemetry & predictive-anomaly pipeline**.

Engineered to bridge live industrial data pipelines with real-time 3D visualization, two-way operator controls, dynamic floor heatmaps, shift replay scrubbing, and early overheat prediction — with zero third-party runtime plugins and zero required external 3D modeling.

---

## Demo

<!-- Drag & drop FactoryTwin_Demo_1080p.mp4 on its own line below in GitHub's web editor (auto-embeds as an inline video player), or paste your YouTube link here. -->


https://github.com/user-attachments/assets/93959cc5-571e-440d-a24e-36585644927c


---

## Screenshots

| Nominal (`OK`) | Predictive Early Warning (`PRE-FAULT`) | Active Fault (`FAULT`) |
| :---: | :---: | :---: |
| ![Nominal](assets/screenshot_nominal.jpg) | ![Pre-Fault](assets/screenshot_prefault.jpg) | ![Fault](assets/screenshot_live_fault.jpg) |

---

## Architecture

```text
Python Simulator (Tools/telemetry/telemetry_sim.py)
  ├─ 4 industrial machines (CNC Mill, Robotic Welder, Thermal Press, Gantry)
  ├─ 4 AGVs on closed waypoint loops (slow down near FAULT zones)
  ├─ Predictive Overheat Detector (EWMA + OLS slope + z-score ETA)
  ├─ UDP Stream  -> udp://127.0.0.1:9005 @ 10 Hz (JSON snapshots)
  └─ HTTP API   <-  http://127.0.0.1:8080/api/control (two-way commands)
          │
          ▼
UE 5.9 Pure C++ Core (Source/FactoryTwin/)
  ├─ UFactoryTelemetrySubsystem   (non-blocking UDP drain, HTTP POST, Replay buffer)
  ├─ AFactoryTwinManager          (binds/spawns machines, AGVs, heatmap, selection)
  ├─ AFactoryMachineActor         (emissive beacons, vibration shake, swappable mesh slot)
  ├─ AFactoryAGVActor             (smooth interpolation between waypoints, LED strip)
  └─ AFactoryHeatmapActor         (dynamic 72x44 BGRA Texture2D: THERMAL / POWER / RISK)
          │
          ▼
Pure C++ Slate Operator Dashboard (SFactoryDashboardWidget)
  ├─ Top KPI Bar                  (Faults · Early Warn · Throughput · Power · Avg Temp · FPS / Draw Calls)
  ├─ Right Inspector              (clickable machines/AGVs, Anomaly Score, ETA, vector sparkline, controls)
  └─ Bottom Control Bar           (LIVE / REPLAY · Play/Pause · Speed · Event-marked scrubber · Heatmap · Cameras)
```

---

## Key Features

- **Real-time 10 Hz UDP telemetry** (`Sockets` + `Networking` + `Json` — zero third-party dependencies).
- **Non-blocking buffer draining** in `UFactoryTelemetrySubsystem` so UE5 always renders the newest packet without drift.
- **Two-way digital twin control** via HTTP `POST /api/control` (`INJECT HEAT`, `CLEAR`, `CLEAR ALL`, `pause`, `resume`, `reset`).
- **Predictive overheat anomaly detector** (`anomaly_detector.py`): online EWMA baseline + rolling linear slope (`dT/dt`) + composite z-score + Time-to-Overheat ETA.
  - Verified on the recorded 180s demo shift: warns on `MCH-03` at **`t=45.0s`** before `FAULT` at **`t=75.5s`** (**`30.5s` predictive lead time**) with **`0` false positives** on a 360-frame normal shift.
- **Dynamic 3D Floor Heatmap** (`AFactoryHeatmapActor`): `72×44` transient `UTexture2D` with **Thermal**, **Power**, **Risk (Anomaly)**, and **Off** modes plus subtle 2 m grid overlay and AGV thermal wakes.
- **Shift Replay Scrubber** (`Tools/telemetry/shift_replay.json`): works immediately even when Python isn't running, with **colored event markers** (`WARN`, `PRE-FAULT`, `FAULT`) painted above the timeline slider.
- **On-screen Performance Readout**: live `FPS`, frame `ms`, and `GNumDrawCallsRHI`.
- **Swappable Art Pipeline**: built cleanly with industrial-lit engine primitives today; every `AFactoryMachineActor` and `AFactoryAGVActor` exposes a `CustomBodyMesh` slot so Blender or Fab assets drop in without touching C++.

---

## Quick Start

### 1. Start the live Python telemetry simulator *(no `pip install` needed)*
```powershell
python Tools/telemetry/telemetry_sim.py
```
- Streams UDP JSON to `127.0.0.1:9005` @ `10 Hz`
- Serves HTTP control API on `http://127.0.0.1:8080/api/control`
- Optional flags: `--scenario normal`, `--hz 10`, `--no-http`

### 2. Open & Play in Unreal Engine 5.9
1. Open `FactoryTwin.uproject` (defaults straight to `/Game/FactoryTwin/Maps/L_FactoryBay`).
2. Press **Play (PIE)** — the app auto-connects to `LIVE UDP :9005` if `telemetry_sim.py` is running, or plays back `Tools/telemetry/shift_replay.json` automatically if offline.
3. Click any **3D machine or AGV** (or a row on the right panel) to inspect it, toggle **Heatmap** modes, scrub the **Replay** bar, or click **INJECT HEAT / CLEAR** to drive the simulator live.

### Controls
- **Left Click:** Select 3D machine or AGV
- **Right Mouse Drag:** Orbit camera
- **Scroll Wheel:** Zoom
- **WASD / Arrow Keys:** Pan camera
- **Keys `1`–`4`:** Camera presets (`OVERVIEW`, `MACHINES`, `AGVS`, `TOP`)

---

## Regenerating Assets / Replay Data

- **Re-record 180s shift replay + check anomaly lead time:**
  ```powershell
  python Tools/telemetry/record_shift.py
  ```
- **Rebuild materials & `L_FactoryBay` level from scratch (optional):**
  ```powershell
  & "<UE_5.9>\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" `
    "<path-to-repo>\FactoryTwin.uproject" `
    -ExecutePythonScript="<path-to-repo>\Tools\ue_scripts\build_factory_bay.py" `
    -unattended -nop4 -nosplash
  ```

---

## Repository Layout

- `Source/FactoryTwin/` — UE 5.9 C++ runtime module & pure Slate operator UI
- `Tools/telemetry/` — Python simulator, predictive anomaly detector, shift recorder, `shift_replay.json`, debug UDP receiver
- `Tools/ue_scripts/` — Automated material & level builder script for `L_FactoryBay`
- `Content/FactoryTwin/` — Compiled PBR/emissive/heatmap materials & `L_FactoryBay.umap`
- `assets/` — README screenshots
