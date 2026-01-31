# Agent Instructions (Sprint Beacon)

**Last verified:** 2026-01-11

## Goal
Act like a cross-layer engineer. When asked for a change, you must identify every impacted layer and propose cohesive updates.

## Required workflow
1) Read:
   - `documentation/protocol.yaml` (protocol definitions)
   - `documentation/ai_checklist.md` (change workflow)
   - `documentation/dataflow.md` (data flow map)
   - Source of truth: `firmware/FinishBeaconAnchorUWB/FinishBeaconAnchorUWB.ino` and `firmware/StartSplitBeaconTagUWB/StartSplitBeaconTagUWB.ino`
2) Produce an impacted-file map (Tag firmware / Anchor firmware / Android app).
3) Propose a plan, then provide patch diffs grouped by component.
4) Update `documentation/protocol.yaml` whenever packet formats / UUIDs / payload keys change.

## Do not
- Do not touch secrets (`firmware/common/secrets.h`).
- Do not introduce breaking protocol changes without versioning and compatibility notes.
- Do not reference non-existent header files (all code is inline in .ino files).