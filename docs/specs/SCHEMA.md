# AURA Data Schema (MQTT contract)

| | |
|---|---|
| Schema version | 0.1 (draft) |
| Status | **Proposed. Not agreed yet.** Review before firmware or dashboard code depends on it. |
| Last updated | 20 December 2026 |
| Owner | Mufid (software) |

This is the contract between the AURA firmware and the dashboard. Both sides are written against this file, so they can be built separately and still work together. What AURA must do is in [PRD.md](PRD.md); how the parts connect is in [ARCHITECTURE.md](../design/ARCHITECTURE.md).

Decided so far (15 December 2026): messages go through an MQTT broker, with username, password, and TLS. Everything else in this file is a proposal.

## 1. Conventions

- **Encoding:** UTF-8 JSON, one object per message.
- **Units:** temperature in degrees Celsius, humidity in percent, light in lux, durations in seconds. Unit is part of the field name where it helps (`temp_c`, `lux`).
- **Time:** `ts` is Unix time in seconds (UTC). If the device clock is not set yet, `ts` is `null`.
- **Versioning:** every message has `"v": 1`. A breaking change raises `v` and is recorded in section 8.
- **Missing values:** a sensor that is not installed or not readable sends `null` and sets its `ok` flag to `false`. Never send a made-up value.
- **Field names:** `snake_case`.
- **Device ID:** `<device_id>` is a short lowercase ID set during setup, for example `aura-01`. It must not contain a person's name or address.

## 2. Topic tree

```text
aura/<device_id>/status        device online/offline      retained   QoS 1
aura/<device_id>/telemetry     sensor readings            not kept   QoS 0
aura/<device_id>/state         AC and device state        retained   QoS 1
aura/<device_id>/event         things that happened       not kept   QoS 1
aura/<device_id>/cmd           commands to the device     not kept   QoS 1
aura/<device_id>/cmd/result    answer to each command     not kept   QoS 1
aura/<device_id>/config        settings (desired)         retained   QoS 1
aura/<device_id>/config/current settings in use           retained   QoS 1
```

Who publishes what:

| Topic | Device | Dashboard |
|---|---|---|
| `status`, `telemetry`, `state`, `event`, `cmd/result`, `config/current` | publishes | subscribes |
| `cmd`, `config` | subscribes | publishes |

Broker access control (Proposed): the device account may only publish and subscribe under its own `aura/<device_id>/`. The dashboard account may read everything under `aura/` and write only to `cmd` and `config`.

## 3. Messages from the device

### 3.1 `status` (retained, set as MQTT Last Will)

```json
{ "v": 1, "online": true, "fw": "0.1.0", "ts": 1798790400 }
```

The device sets a Last Will of `{ "v": 1, "online": false }` on this topic, so the dashboard sees "offline" when the device drops.

### 3.2 `telemetry` (every 30 s, Proposed interval)

```json
{
  "v": 1,
  "ts": 1798790400,
  "temp_c": 29.5,
  "humidity_pct": 78,
  "temp_sensor": "dht22",
  "temp_ok": true,
  "lux": 120,
  "lux_ok": true,
  "outlet_temp_c": null,
  "outlet_ok": false,
  "presence": "occupied",
  "radar": { "target": "still", "moving_cm": null, "still_cm": 180, "ok": true }
}
```

| Field | Type | Values |
|---|---|---|
| `temp_sensor` | string | `dht22`, `sht31` |
| `presence` | string | `unknown`, `occupied`, `leaving`, `empty` (see ARCHITECTURE section 6) |
| `radar.target` | string | `none`, `moving`, `still`, `both` |
| `radar.moving_cm`, `radar.still_cm` | number or null | Distance of the moving and still target |
| `outlet_temp_c` | number or null | DS18B20 at the AC outlet, `null` when not installed |

### 3.3 `state` (retained, sent on every change)

```json
{
  "v": 1,
  "ts": 1798790400,
  "ac": {
    "power": "on",
    "mode": "cool",
    "setpoint_c": 24,
    "fan": "auto",
    "source": "button",
    "confirmed": false
  },
  "compressor_wait_s": 0,
  "automation": { "empty_off": true, "empty_timeout_s": 900 },
  "quiet_mode": false
}
```

| Field | Values |
|---|---|
| `ac.power` | `on`, `off`, `unknown` |
| `ac.mode` | `cool`, `dry`, `fan`, `auto`, `heat`, `unknown` (only modes the AC model supports) |
| `ac.fan` | `auto`, `low`, `mid`, `high`, `unknown` |
| `ac.source` | Who caused the last change: `app`, `local`, `button`, `automation`, `schedule`, `remote` (original AC remote seen by the IR receiver) |
| `ac.confirmed` | `true` only when the DS18B20 outlet probe shows the AC is really cooling. Without the probe it stays `false`, and the state is what AURA sent or heard, not a measurement. |
| `compressor_wait_s` | Seconds left before the AC may be turned on again (3-minute rule). `0` when free. |

### 3.4 `event`

```json
{ "v": 1, "ts": 1798790400, "type": "auto_off", "detail": { "empty_for_s": 900 } }
```

| `type` | When |
|---|---|
| `boot` | Device started. `detail.reset_reason`. |
| `auto_off` | AC turned off by the empty-room rule. |
| `schedule_run` | A schedule fired. |
| `remote_seen` | Original AC remote used. |
| `cmd_held` | An "on" command is waiting for the 3-minute compressor delay. |
| `cmd_refused` | A command was refused. `detail.reason`: `compressor_wait`, `sensor_error`, `boot_grace`, `unknown_code`. |
| `sensor_error` / `sensor_ok` | A sensor failed or recovered. `detail.sensor`. |
| `ac_on_room_empty` | AC is on while the room is empty (for notifications). |
| `room_too_hot` | Room temperature above the threshold (threshold Open). |

## 4. Messages to the device

### 4.1 `cmd`

Every command has an `id` chosen by the sender, so the answer can be matched.

```json
{ "v": 1, "id": "c-7f3a", "type": "ac_set", "power": "on", "mode": "cool", "setpoint_c": 24, "fan": "auto" }
```

| `type` | Fields | Notes |
|---|---|---|
| `ac_set` | any of `power`, `mode`, `setpoint_c`, `fan` | Goes through the safety gate. Missing fields keep their current value. |
| `ir_send` | `code_name` | Sends a learned code (TV, fan). Only names already stored on the device. |
| `ir_learn` | `code_name` | Next code heard by the receiver is stored under this name. |
| `ping` | none | Device answers on `cmd/result`. |

Raw IR timings are never accepted over the network. Only stored code names can be sent.

### 4.2 `cmd/result`

```json
{ "v": 1, "id": "c-7f3a", "ok": false, "reason": "compressor_wait", "retry_after_s": 95 }
```

`reason` uses the same values as `cmd_refused` in section 3.4.

### 4.3 `config` (desired) and `config/current` (in use)

```json
{
  "v": 1,
  "empty_off": true,
  "empty_timeout_s": 900,
  "quiet_mode": false,
  "screen_off_when_dark": true,
  "schedules": [
    { "id": "s1", "days": ["mon", "tue", "wed", "thu", "fri"], "time": "21:00", "action": { "power": "on", "mode": "cool", "setpoint_c": 25 } }
  ]
}
```

The device validates the settings, stores what it accepts, and publishes the result on `config/current`. Invalid values are rejected with an `event` of type `cmd_refused`. Limits (Proposed): `empty_timeout_s` from 300 to 7200; `setpoint_c` from 16 to 30.

## 5. Safety rules visible in the schema

- The dashboard cannot bypass the 3-minute compressor delay. It can only see `compressor_wait_s` and the refusal.
- Automation refusals for sensor errors appear as events, so the owner understands why the AC did not switch.
- No command is accepted from a topic outside the device's own `aura/<device_id>/`.

## 6. Data that must never appear in messages

WiFi passwords, MQTT credentials, OTA passwords, API tokens, a person's name, home address, or location. The repository is public, and example messages in this file use made-up values.

## 7. Optional history storage (Supabase, only if needed)

If history (PRD FR-17) is stored in Supabase, a server-side job (not the device) writes these tables from the MQTT messages. Proposed, for review when the dashboard starts:

| Table | Columns |
|---|---|
| `telemetry` | `device_id`, `ts`, `temp_c`, `humidity_pct`, `lux`, `presence` |
| `ac_events` | `device_id`, `ts`, `power`, `mode`, `setpoint_c`, `source` |

## 8. Change log

| Version | Date | Change |
|---|---|---|
| 0.1 | 20 Dec 2026 | First draft. |
