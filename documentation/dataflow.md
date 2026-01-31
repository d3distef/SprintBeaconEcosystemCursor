# Dataflow Map

**Last verified:** 2026-01-11 (against current firmware)

| Feature / Field | Origin | UWB Tag→Anchor | Anchor State | BLE Anchor→App | App UI |
|---|---|---|---|---|---|
| start_age_field | Tag | TAG_SEND_V1 (4 ASCII chars: "0000"-"9999" or "-001") | parsed to tags[].lastStartAge, tagStartReceivedMs | status_json.have_start, status_json.tags[].startAge | drives timer edges |
| uwb_distance_cm | UWB module | +ANCHOR_RCV distance field (not in payload) | tags[].distance_cm | status_json.uwb_cm, status_json.tags[].uwb_cm, range_cm characteristic | Main screen |
| tof_cm | Anchor (ToF sensor) | n/a | tof_cm | status_json.tof_cm | Main screen |
| sprint_ms | Anchor derived | n/a | sprintMs | sprint_ms characteristic, status_json.sprint_ms | Main + history |
| phase | Anchor state machine | n/a | phase (STANDBY/ARMED/COUNTDOWN/RUNNING/FINISHED) | status_json.phase | Main screen |
| start_mode | Anchor config | n/a | startMode (AUTO_START/TAG_START) | status_json.start_mode | Settings/display |
