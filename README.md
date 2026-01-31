# Sprint Beacon Timing System

Sprint Beacon is a complete **wireless timing system** designed for sprint athletics, fitness testing, and reaction‑time measurement.

It is built from scratch using:

- **ESP32‑S3 firmware** (Anchor + Tag, Arduino IDE)
- **UWB modules (RYUW122)**
- **VL53L1X ToF finish sensor**
- **Custom PCBs**
- **3D‑printed enclosures**
- **Native Android mobile app (Kotlin / Jetpack Compose)**
- **Optional Python backend**

This repository contains **every part of the project**—firmware, hardware designs, mobile app, documentation, tests, and tools—organized as a single, end‑to‑end system.

---

## 📁 Repository Structure (current)

> Folder names reflect the current on‑disk layout and are intentionally left unchanged.

```
Sprint Beacon/
│
├── firmware/
│   ├── FinishBeaconAnchorUWB/
│   │   └── FinishBeaconAnchorUWB.ino
│   ├── StartSplitBeaconTagUWB/
│   │   ├── StartSplitBeaconTagUWB.ino
│   │   └── README.md
│   └── common/
│       ├── SBLog.h, SBLog.cpp, SBLogPage.h  # Web logging system
│       └── secrets.h                        # WiFi credentials (local-only)
│
├── hardware/
│   ├── pcb_anchor/
│   ├── pcb_tag/
│   └── datasheets/
│
├── 3d models/
│
├── mobile app/
│   └── MVPBLE-main/        # Android Studio / Gradle project
│
├── backend/
│
├── documentation/
│   ├── protocol.yaml      # single source of truth for packets + UUIDs
│   ├── architecture.md
│   ├── dataflow.md
│   ├── ai_checklist.md
│   └── change_playbook.md
│
├── tests/
│
├── tools/
│
├── .cursorrules           # Cursor agent rules (cross-layer enforcement)
├── .gitignore
└── README.md
```

---

## 🚀 System Overview

### Anchor Beacon (Finish Gate)
- Fixed unit at the finish line  
- Measures sprint completion using **ToF + UWB**
- Acts as BLE peripheral for the mobile app
- Aggregates Tag telemetry and exposes live status/timing

### Tag Beacon (Athlete / Tracker)
- Worn by the athlete  
- Periodically transmits telemetry to Anchor via **UWB**
- Provides start event age information
- Uses BLE only for pairing and configuration

### Mobile App (Android)
- Native Android app written in **Kotlin + Jetpack Compose**
- Connects to Anchor via BLE
- Displays live timing, range, and status
- Stores completed runs and displays history

> **Note:** Mobile app paths (e.g., `mobile app/MVPBLE-main/`) are referenced in documentation, but the internal structure was not fully audited and may differ from descriptions.

---

## 📡 UWB Payload Format (Tag → Anchor)

Tag transmits a compact ASCII payload approximately every 300 ms.

```
TTTT
```

Where:
- `TTTT` = age since start event (4 ASCII characters)
  - `0000–9999` = milliseconds since start (clamped to 9.999s)
  - `-001` = no start event detected (sentinel value)

Example:
```
0042
-001
```

> **Note:** Battery field was removed in protocol v0.2. See `documentation/protocol.yaml` for version history.

> Authoritative definitions and future extensions live in  
> `documentation/protocol.yaml`.

---

## 🔁 BLE Interface

### Anchor → Android
The Anchor exposes a BLE service with multiple characteristics:
- **STATUS (JSON)** – primary extensible channel for new fields
- **CONTROL (JSON)** – commands (arm/disarm, mode selection)
- **RANGE (uint16)** – ToF distance in cm
- **SPRINT (uint32)** – sprint time in ms

### Tag → Android (Pairing)
The Tag exposes BLE characteristics for pairing:
- **STATUS (JSON)** – pairing status and device info
- **UWB_INFO (JSON)** – Tag's UWB address (READ)
- **NETWORK_CFG (JSON)** – receives Anchor network config (WRITE)
- **CONTROL (JSON)** – pairing mode commands (WRITE)

All UUIDs and formats are defined in:
```
documentation/protocol.yaml
```

---

## 🛠 Development Tools

- Arduino IDE (ESP32‑S3 board support)
- NimBLE‑Arduino (BLE stack)
- Android Studio (Kotlin / Gradle)
- KiCad / EasyEDA (PCBs)
- SolidWorks / Fusion 360 (mechanical)
- Cursor IDE (AI‑assisted development)

---

## 🧠 AI‑Assisted Development

This repo is structured for **cross‑layer AI assistance** using Cursor:

- `.cursorrules` enforces protocol‑first changes
- `documentation/` provides architectural context
- Agents are expected to update **Tag → Anchor → BLE → App** together

See:
- `documentation/ai_checklist.md`
- `documentation/change_playbook.md`

---

---

## 📋 Documentation Contract

This repository maintains documentation hygiene through the following rules:

1. **Source of Truth:** Documentation must match the current repo tree and compiling firmware.
   - Firmware source of truth: `firmware/FinishBeaconAnchorUWB/FinishBeaconAnchorUWB.ino` and `firmware/StartSplitBeaconTagUWB/StartSplitBeaconTagUWB.ino`
   - Protocol source of truth: `documentation/protocol.yaml`

2. **Update Together:** Documentation must be updated in the same commit as behavior changes.
   - When firmware changes, update relevant docs immediately.
   - When protocol changes, update `protocol.yaml` and related docs.

3. **Historical Docs:** Outdated documentation must be archived or explicitly labeled.
   - Historical docs are moved to `documentation/_archive/` with a banner indicating they are outdated.
   - Active docs must have a `last_verified` date.

4. **No Invented Features:** Do not document features not present in the firmware.
   - Only document what exists in the source code.
   - Mark planned features as "TODO" or "not implemented" if mentioned.

5. **Path Accuracy:** All file paths must reference actual files in the repository.
   - Do not reference non-existent headers or modules.
   - Verify paths before documenting them.

---

## 📝 License
Add your preferred license.

---

## 👤 Author

**Daren DiStefano**  
Creator of the Sprint Beacon system
