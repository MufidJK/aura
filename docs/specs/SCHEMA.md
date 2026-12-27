# AURA Data Schema (MQTT contract)

| | |
|---|---|
| Schema version | 0.5 (draft) |
| Status | **Proposed. Not agreed yet.** Review before firmware or dashboard code depends on it. |
| Last updated | 27 December 2026 |
| Owner | Mufid (software) |

This is the contract between the AURA firmware and the dashboard. Both sides are written against this file, so they can be built separately and still work together. What AURA must do is in [PRD.md](PRD.md); how the parts connect is in [ARCHITECTURE.md](../design/ARCHITECTURE.md).

Decided so far (15 December 2026): messages go through an MQTT broker, with username, password, and TLS (TLS may be off only for a LAN test broker, decided 21 December 2026; the hosted broker is EMQX Cloud Serverless). Everything else in this file is a proposal.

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
aura/<device_id>/radar/live    live radar data, on request not kept  QoS 0
aura/<device_id>/radar/setup   the radar's own settings   retained   QoS 1
aura/<device_id>/cooling       the last 3 AC sessions     retained   QoS 1
aura/<device_id>/update        how a firmware update goes retained   QoS 1
```

Who publishes what:

| Topic | Device | Dashboard |
|---|---|---|
| `status`, `telemetry`, `state`, `event`, `cmd/result`, `config/current`, `radar/live`, `radar/setup`, `cooling`, `update` | publishes | subscribes |
| `cmd`, `config` | subscribes | publishes |

Delivery rules (since v0.2, implemented by the firmware):

- The device connects with a **clean session**, keepalive 60 s, and subscribes only to its own `cmd` and `config`. The Last Will is on `status` (section 3.1).
- A **retained message on `cmd` is ignored** (it is logged, never acted on): a command is a one-time order, so the dashboard must publish `cmd` with the retain flag off. A retained message on `config` is expected and applied (section 4.3).
- A message over **512 bytes** on `cmd` or `config` is dropped, with a line in the device log. A message that is not valid JSON is refused (a `cmd` is answered on `cmd/result` only if its `id` can be read, section 4.2).

Broker access control (Proposed): the device account may only publish and subscribe under its own `aura/<device_id>/`. The dashboard account may read everything under `aura/` and write only to `cmd` and `config`.

## 3. Messages from the device

### 3.1 `status` (retained, set as MQTT Last Will)

```json
{ "v": 1, "online": true, "fw": "0.1.0", "ts": 1798790400 }
```

The device sets a Last Will of `{ "v": 1, "online": false }` on this topic, so the dashboard sees "offline" when the device drops.

### 3.2 `telemetry` (every 15 s, decided 24 December 2026)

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
    "mode": null,
    "setpoint_c": null,
    "fan": null,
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
| `ac.mode` | `cool`, `dry`, `fan`, `auto`, `heat`, `unknown` (only modes the AC model supports). **`null` in this version** (the firmware only replays the learned ON and OFF codes). |
| `ac.setpoint_c` | A number. **`null` in this version.** |
| `ac.fan` | `auto`, `low`, `mid`, `high`, `unknown`. **`null` in this version.** |
| `ac.source` | Who caused the last change: `app` (a `cmd` from the network), `local` (the serial console), `button`, `automation`, `schedule` (not sent yet), `remote` (original AC remote seen by the IR receiver). `null` until something has changed the AC since boot. |
| `ac.confirmed` | `true` only when the DS18B20 outlet probe shows the AC is really cooling. Without the probe it stays `false`, and the state is what AURA sent or heard, not a measurement. |
| `compressor_wait_s` | Seconds left before the AC may be turned on again (3-minute rule), rounded up. `0` when free. While it counts down the device sends `state` at most once every 5 s, so use `ts` and this value to run a countdown on the screen. |

`state` is sent on every change of `ac.power`, `ac.source`, `automation.empty_off`, `automation.empty_timeout_s`, or `quiet_mode`, and at every connection. A change that is made on the device itself (serial console) is sent too.

### 3.4 `event`

```json
{ "v": 1, "ts": 1798790400, "type": "auto_off", "detail": { "empty_for_s": 900 } }
```

| `type` | When |
|---|---|
| `boot` | Device started. `detail.reset_reason`. Sent once per boot, at the first connection. |
| `auto_off` | AC turned off by the empty-room rule. `detail.empty_for_s`. |
| `schedule_run` | A schedule fired. Not sent yet. |
| `remote_seen` | Original AC remote used. `detail.power` (`on` or `off`). |
| `cmd_refused` | A command or a `config` was refused (also an automatic off that the safety gate refused). `detail.reason`, see below. Also `detail.source` (`app` or `automation`), `detail.id` (the command, if it had one), `detail.retry_after_s` (only for `compressor_wait` and `too_fast`), `detail.field` (for a refused `config`). |
| `sensor_error` / `sensor_ok` | A sensor failed or recovered. `detail.sensor`: `room`, `light`, `radar`, `clock`. |
| `ac_on_room_empty` | AC is on while the room is empty (for notifications). Not sent yet. |
| `room_too_hot` | Room temperature above the threshold (threshold Open). Not sent yet. |

The **reasons** (`detail.reason` here, and `reason` in `cmd/result`, section 4.2) are the same words everywhere:

| Reason | Meaning |
|---|---|
| `compressor_wait` | An ON less than 3 minutes after the last OFF (or after boot). `retry_after_s` says how long. |
| `too_fast` | Another AC command went out less than 2 s ago. `retry_after_s` says how long. |
| `no_code` | The IR code for this command has not been learned on the device. |
| `boot_grace` | The automation, within 2 minutes of boot. |
| `presence_unknown` | The automation, while the room state is unknown. |
| `presence_degraded` | The automation, while only the radar's OUT pin works. |
| `sensor_error` | The automation, while the radar is in error. |
| `off_code_not_real` | The automation, with an OFF code that the device cannot read as a real "power off" (a toggle code). |
| `automation_on` | The automation tried to turn the AC on (never allowed). |
| `update_locked` | An `ota_start` after 5 wrong proofs in a row, for 15 minutes. `retry_after_s` says how long. |
| `wrong_password` | An `ota_start` with a wrong `proof`. |
| `update_running` | An `ota_start` while another update runs. |
| `update_trial` | An `ota_start` while the firmware in use is still on trial. |
| `not_newer` | An `ota_start` with a version that is not higher than the one in use. |
| `failed_before` | An `ota_start` with a version that is not higher than the last one that crashed or broke a sensor. |
| `ac_on` | An `ota_start` while the AC is known to be on. |
| `ir_busy` | An `ota_start` while an IR code is being sent or learned. |
| `unsupported` | A valid message that this version does not do (`ir_send`, `ir_learn`, `mode`, `setpoint_c`, `fan`). |
| `invalid` | Not valid JSON, not an object, a wrong or missing field, a `v` that is not 1, or a value out of range. |

A command that is refused is **not held and sent later** (the v0.1 event `cmd_held` is removed). The dashboard asks again after `retry_after_s`.

### 3.5 `radar/live` (once per second, only while a live session runs)

```json
{
  "v": 1, "ts": 1798790400, "ok": true,
  "target": "still", "moving_cm": null, "still_cm": 180,
  "move_energy": [12, 9, 14, 8, 6, 5, 3, 2, 2],
  "still_energy": [0, 0, 72, 65, 20, 11, 8, 6, 5],
  "lux": 120, "lux_ok": true
}
```

| Field | Meaning |
|---|---|
| `ok`, `target`, `moving_cm`, `still_cm` | Exactly as `radar.*` in `telemetry` (section 3.2): `ok` is `false` when the radar is stale, and then the other three are `null`. |
| `move_energy`, `still_energy` | Energy 0 to 100 of zones 0 to 8, always 9 numbers. **Both are `null`** when `ok` is `false`, or when the last radar report has no energy per zone. |
| `lux`, `lux_ok` | The same value and rounding as in `telemetry`. |

The dashboard starts a session with the command `radar_live` (section 4.1). **The session stops by itself after 60 seconds** unless the dashboard sends the command again. The reason is the traffic: EMQX Serverless has 1 GB per month, sent and received together, and one open Radar page uses about 2.4 MB per hour (an estimate, not a measurement). A closed laptop must not leave the data running.

A live message that cannot be sent is dropped. It is never queued or repeated.

### 3.6 `radar/setup` (retained, sent at every connection)

What the radar said about its own settings when the device started. Read-only: no message changes these settings.

```json
{
  "v": 1, "ok": true, "max_move_zone": 8, "max_still_zone": 8,
  "move_limits": [50, 50, 40, 30, 20, 15, 15, 15, 15],
  "still_limits": [0, 0, 40, 40, 30, 30, 20, 20, 20],
  "unoccupied_s": 5
}
```

| Field | Meaning |
|---|---|
| `ok` | `true` when the radar answered at start. When it is `false`, all other fields except `v` are `null`. |
| `max_move_zone`, `max_still_zone` | The farthest zone the radar uses for a moving and for a still target. |
| `move_limits`, `still_limits` | The energy limit of zones 0 to 8, always 9 numbers. |
| `unoccupied_s` | How long the radar itself waits after the last detection before it reports no target. This is not the empty-room timeout of AURA. |

The message is sent with `"ok": false` too, because its presence tells a dashboard that this firmware knows `radar_live`.

### 3.7 `cooling` (retained, sent at every connection and when an AC session starts or ends)

The room temperature of the last 3 AC sessions, for the cooling forecast (PRD FR-21). The device only remembers and sends these numbers. The dashboard calculates the forecast, and nothing the device does depends on it (PRD SR-13).

```json
{
  "v": 1, "on_ts": 1798790400, "step_min": 5,
  "sessions": [
    [31.6, 31.3, 31, 30.7, 30.4, 30.1, 29.8, 29.5, 29.2, 28.9, 28.6, 28.3, 28, 27.7, 27.4, 27.1, 26.8, 26.5, 26.2],
    [31.6, 31.3, 31, 30.7, 30.4, 30.1, 29.8],
    [31.6, 31.3, null, 30.7, 30.4, 30.1, 29.8]
  ]
}
```

| Field | Meaning |
|---|---|
| `on_ts` | When the AC of the session that is running now turned on. `null` when no session is running, or when the device clock was not set. |
| `step_min` | Minutes between two temperatures. The first one is from the moment the AC turned on. |
| `sessions` | 0 to 3 finished sessions, oldest first, each with at most 19 temperatures (90 minutes). `null` is a missing reading. A fourth session replaces the oldest one, so the message and the storage never grow. |

What counts as a session is the same as in the test of the forecast ([ai/cooling](../../ai/cooling/README.md)): the AC was known to be off for at least 30 minutes before, and then on for at least 30 minutes. A pause of at most 15 minutes is part of the session. More than 2 missing temperatures in a row, or an unknown AC state, end it. A session that runs while the device restarts is lost.

Firmware before v0.4 does not send this message, and the dashboard then does not mention the forecast. **Status:** the parts are in the firmware (`firmware/lib/aura_cooling/`, `aura_net`), but `main.cpp` does not use them yet.

### 3.8 `update` (retained, sent at every connection and on every change)

How an update of the firmware goes ([OTA.md](../design/OTA.md)). Only firmware that can update itself sends it, so without this message the dashboard offers no update. One of these forms:

```json
{ "v": 1, "state": "idle", "last": null }
```

```json
{ "v": 1, "state": "downloading", "version": "0.3.0", "progress_pct": 40 }
```

```json
{ "v": 1, "state": "idle", "last": { "version": "0.3.0", "ok": false, "reason": "crash" } }
```

| `state` | Fields | Meaning |
|---|---|---|
| `idle` | `last` | No update is running. `last` is the result of the last one, or `null`. |
| `downloading` | `version`, `progress_pct` | The file is being downloaded. Sent again after every 10 percent or more. |
| `restarting` | `version` | The file is complete and its signature is right. The device restarts now. |
| `trial` | `version` | The new firmware runs and has 5 minutes to prove itself. |

`last.reason` is only there when `ok` is `false`. The device then runs the firmware from before:

| `reason` | Meaning |
|---|---|
| `download` | The download failed or was interrupted. |
| `signature` | The file is not signed by the team. It was never started. |
| `no_connection` | The new firmware did not reach the broker within 5 minutes. |
| `sensor_error` | A sensor that worked before is in error with the new firmware. |
| `crash` | The new firmware restarted by itself. |
| `power_cut` | The device lost power, or was reset, during the trial. |

**Status:** proposed, and no firmware sends it yet. The dashboard and the simulated device already know it.

## 4. Messages to the device

### 4.1 `cmd`

Every command has an `id` chosen by the sender, so the answer can be matched.

```json
{ "v": 1, "id": "c-7f3a", "type": "ac_set", "power": "on", "mode": "cool", "setpoint_c": 24, "fan": "auto" }
```

| `type` | Fields | Notes |
|---|---|---|
| `ac_set` | `power`; later also `mode`, `setpoint_c`, `fan` | Goes through the safety gate with the source `app`. **This version only does `power`**: `"on"` or `"off"` is required, and a message that has `mode`, `setpoint_c`, or `fan` (even as `null`) is refused as `unsupported`. Later versions: missing fields keep their current value. |
| `ir_send` | `code_name` | Sends a learned code (TV, fan). Only names already stored on the device. **Not in this version**: refused as `unsupported`. |
| `ir_learn` | `code_name` | Next code heard by the receiver is stored under this name. **Not in this version**: refused as `unsupported`. |
| `ping` | none | Device answers `ok: true` on `cmd/result`. |
| `radar_live` | none | Starts live radar data on `radar/live` (section 3.5) for **60 seconds** from now. Device answers `ok: true` on `cmd/result`. |
| `ota_start` | `version`, `proof` | Starts an update to this firmware release. `version` is three numbers, for example `"0.3.0"`. `proof` shows that the sender knows the update password, which is never sent: HMAC-SHA256 with the password as the key, as 64 lowercase hex digits, of the text `aura-ota`, the device ID, `version`, and `id`, with a line feed (`\n`) between them. The device answers on `cmd/result` before it starts, and then tells the rest on `update` (section 3.8). **Not in the firmware yet**: refused as `invalid`. |

Rules of this version:

- `id` is required: a string of 1 to 32 characters. `v` must be the number 1.
- A `type` that is not in the table is refused as `invalid`.
- The safety gate treats `app` like the button: a command to turn the AC **off** is always allowed. A command to turn it **on** is refused during the compressor rest (`compressor_wait`) and, with the other safety rules, when no code is learned or another command went out less than 2 s ago. See [ARCHITECTURE.md](../design/ARCHITECTURE.md) section 7.
- `radar_live` again while a session runs starts a new 60 seconds. There is no stop command: without a renewal the session ends by itself. Other fields in the message are ignored. It never touches the AC, the safety gate, the automation, or presence.
- A message on `cmd` with the **retain flag** is ignored (section 2).
- The device does not remember an `id`: if the broker delivers the same QoS 1 command twice, it is acted on twice (the 2 s `too_fast` rule is the only protection). Send each command once.

Raw IR timings are never accepted over the network. Only stored code names can be sent.

### 4.2 `cmd/result`

```json
{ "v": 1, "id": "c-7f3a", "ok": false, "reason": "compressor_wait", "retry_after_s": 95 }
```

```json
{ "v": 1, "id": "c-7f3b", "ok": true }
```

`reason` uses the reasons table of section 3.4. `retry_after_s` is only there for `compressor_wait`, `too_fast`, and `update_locked`, in whole seconds, rounded up. `reason` and `retry_after_s` are left out when `ok` is `true`. `ok: true` for `ac_set` means the safety gate allowed it and the IR code was sent, not that the AC changed.

A message that was refused for being invalid or unsupported gets this answer too, if its `id` could be read. If it could not (not JSON, no `id`, an `id` that is not a string of 1 to 32 characters), the device only writes a line in its own log: there is nothing to answer to.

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

The device validates the settings, applies what it accepts, and publishes the result on `config/current`. Limits (Proposed): `empty_timeout_s` from 300 to 7200; `setpoint_c` from 16 to 30.

What this version does with each field:

| Field | This version |
|---|---|
| `empty_off`, `empty_timeout_s`, `quiet_mode` | **Applied**, in RAM only: they are lost at reset. The broker keeps `config` retained, so the device receives it again at every connection and applies it again. |
| `screen_off_when_dark`, `schedules` | **Ignored** (not checked, not applied). `config/current` lists them in `ignored`. |
| any other field | Ignored, not reported. |

The message is **all or nothing**: if `v` is not 1, or any of the three applied fields has the wrong type or is out of range, or the message is over 512 bytes or is not JSON, nothing is applied. The device writes a log line and sends an `event` of type `cmd_refused` with `detail.reason` `invalid`, `detail.source` `app`, and `detail.field` (the field at fault, if one).

`config/current` (retained) shows what is in use:

```json
{ "v": 1, "empty_off": true, "empty_timeout_s": 900, "quiet_mode": false, "ignored": ["schedules"] }
```

`ignored` is an empty list when nothing was ignored; it keeps the answer for the last `config` message until the next one. The three values are always the ones in use, also after a change made on the device itself (the settings menu or the serial console), which is sent on `config/current` too.

## 5. Safety rules visible in the schema

- The dashboard cannot bypass the 3-minute compressor delay. It can only see `compressor_wait_s` and the refusal.
- Automation refusals for sensor errors appear as events, so the owner understands why the AC did not switch.
- No command is accepted from a topic outside the device's own `aura/<device_id>/`.
- A retained `cmd` is never acted on, so a command cannot come back after a reconnect or a reboot.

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
| 0.2 | 21 Dec 2026 | Reasons are now `compressor_wait`, `too_fast`, `no_code`, `boot_grace`, `presence_unknown`, `presence_degraded`, `sensor_error`, `off_code_not_real`, `automation_on`, `unsupported`, `invalid` (`unknown_code` removed). Event `cmd_held` removed: a refused command is not held. `cmd_refused` gets `source`, `id`, `retry_after_s`, `field`. `ac.mode`, `ac.setpoint_c`, `ac.fan` are `null` in this version, and an `ac_set` with them is refused as `unsupported`. A retained `cmd` is ignored, and the device uses a clean session. `config`: which fields are applied (in RAM) and which are ignored, `config/current.ignored`, all-or-nothing, 512-byte limit. `cmd/result`: `ok: true` form, no `reason` when ok. |
| 0.2 | 21 Dec 2026 | Editorial only, the message format is unchanged: the hosted broker is EMQX Cloud Serverless (TLS, username and password), and TLS may be off only for a LAN test broker. |
| 0.3 | 24 Dec 2026 | New command `radar_live` and new topics `radar/live` (live radar data, stops by itself after 60 seconds) and `radar/setup` (the radar's own settings, retained, read-only). `telemetry` every 15 s instead of 30 s. Existing messages do not change, so `v` stays 1. |
| 0.4 | 27 Dec 2026 | New topic `cooling` (the last 3 AC sessions of the room, retained), for the cooling forecast of PRD FR-21. Existing messages do not change, so `v` stays 1. |
| 0.5 | 27 Dec 2026 | New command `ota_start` and new topic `update` (retained), for firmware updates over the internet (PRD FR-20), with the reasons `update_locked`, `wrong_password`, `update_running`, `update_trial`, `not_newer`, `failed_before`, `ac_on`, and `ir_busy`. Existing messages do not change, so `v` stays 1. |
