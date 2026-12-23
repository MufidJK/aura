# AURA Dashboard Design

| | |
|---|---|
| Status | **Proposed.** Decisions marked Decided were made by the team; the rest is for review. |
| Last updated | 22 December 2026 |
| Owner | Mufid (software) |
| Message contract | [SCHEMA.md](../specs/SCHEMA.md), **version 0.2** (on the branch `mufid/firmware-ir-flash` until PR #26 is merged) |
| Visual design | [dashboard/DESIGN.md](../../dashboard/DESIGN.md) |

How the dashboard works, how it stays safe, and in which order it is built. Labels are the same as in [ARCHITECTURE.md](ARCHITECTURE.md): **Decided**, **Proposed**, **Open**.

## 1. Why

The five members of BIPANG want to open one page and see the condition of the room, the way a normal smart home app does it, and turn the AC on or off from there. The first version shows **current values only**. It must work with a simulated device before the hardware is soldered, and with the real device without a code change.

## 2. Scope

| | |
|---|---|
| **In version 1** | Login. Live temperature, humidity, light, presence, AC state. AC on and off. Compressor countdown. Sensor and connection problems. Events since the page was opened. Three settings: empty-room off, its timeout, quiet mode. |
| **Later** | Android app (Capacitor), hosted web app and PWA, control without internet (FR-11, a **Must**, needed before the demo), history (FR-17), notifications (FR-18), English UI. |
| **Not possible yet** | AC temperature, mode, and fan speed. The firmware refuses them as `unsupported`, so the dashboard has no control for them. |
| **Must never happen** | An AC command that arrives later than the moment the user pressed the button. An old value that looks live. A password in the repository or in the built files. |

## 3. Decisions

| # | Decision | Status |
|---|---|---|
| 1 | Vite, React, and TypeScript. The dashboard has no server code, so Next.js adds nothing here. ARCHITECTURE still says Next.js; it is corrected in a separate PR after #26. | Decided (21 Dec, Mufid) |
| 2 | Login with email and password, checked by the **MQTT broker**. One broker account per member, and the username is the email. No OAuth. | Decided (21 Dec, Mufid) |
| 3 | Web app first, then an Android APK with Capacitor from the same code. | Decided (21 Dec, Mufid) |
| 4 | Mosquitto on a laptop first, EMQX Cloud Serverless once the system is stable. | Decided (21 Dec, Mufid, Raden, Faiz) |
| 5 | No TLS is allowed only for a broker on the LAN. | Decided (21 Dec, Raden, SR-10) |
| 6 | First screen: room conditions, current values. History later. | Decided (22 Dec, Raden, Mufid) |
| 7 | Everything below in this document. | Proposed |

### Login: the ways considered

| Way | Trade-off |
|---|---|
| **A. Broker accounts (chosen)** | No server, free, works the same with Mosquitto and EMQX. No "forgot password", and the broker is where accounts are managed. |
| B. Own server with better-auth and a database | Real sessions, password reset, audit log. One more part to run and secure, and a cloud server cannot reach Mosquitto on a laptop. It becomes useful when history or notifications need a server anyway. |
| C. One shared password in the web code | Rejected. Anyone who opens the page source has it. |

The screens talk to a `Transport` interface, not to MQTT, so a move from A to B replaces one module.

## 4. How it runs

| Stage | Dashboard | Broker | Device |
|---|---|---|---|
| 1. Development | `http://localhost:5173` on the laptop | Development broker (JavaScript, `127.0.0.1` only) | Simulated device |
| 2. Team test at home | `http://<laptop-ip>:4173`, opened by any phone or laptop on the same WiFi | Mosquitto on the laptop, ports 1883 and 9001 | Simulated, then the real ESP32 |
| 3. Hosted | `https://` on a static host (Vercel proposed) | EMQX, `wss://` on port 8084 | Real ESP32 over TLS |

- In stages 1 and 2 the laptop must stay on. Only stage 3 runs 24 hours without it.
- **Broker address.** If `VITE_MQTT_URL` is empty, the page uses `ws://<the host in the address bar>:9001`. The same build then works on the laptop and on every phone, also when the laptop gets a new IP address. If it is set, that value is used.
- **Same TLS rule as the firmware:** `ws://` is refused unless the host is `localhost`, `127.0.0.1`, a private IPv4 address, or a name that ends in `.local`. An `https://` page always needs a `wss://` address.
- **Stage 2 uses the built files** (`vite build`, then `vite preview --host`), never the development server on the network. The development server gives access to source files and is only for `localhost`.
- **No secure context in stage 2.** On `http://<ip>` the browser has no `crypto.randomUUID`, no `crypto.subtle`, and no service worker (tested). Command IDs use `crypto.getRandomValues`, and installing as a PWA only works from stage 3.

## 5. Parts

```text
dashboard/
  src/contract/     SCHEMA v0.2 as code: topics, message checks, reasons. Pure.
  src/device/       Device state: one pure reducer, plus the rules "is it fresh?" and
                    "what may the AC button do now?". Pure.
  src/connection/   Transport interface, the MQTT transport, broker address rules.
  src/session/      Login, logout, and where the credentials are kept.
  src/screens/      Login, Room, Settings.
  src/text/         All UI text (Indonesian), so English can be added later.
  tools/            Simulated device, development broker, Mosquitto example files.
```

Pure parts have no React, no MQTT, and no clock of their own (the time is an argument), so they can be unit-tested completely.

## 6. From messages to the screen

Everything that arrives is checked against the schema first. A message that does not fit is dropped and counted, never shown and never a crash.

| Topic | Kept by the broker | What the dashboard does |
|---|---|---|
| `status` | yes | Online or offline. The offline message has no time. |
| `telemetry` | **no**, every 30 s | The first values can take up to 30 s: show "waiting for data", not zeros. |
| `state` | yes | AC state, who changed it, compressor wait, automation, quiet mode. |
| `event` | no | Added to the list, newest first, at most 50, only since the page was opened. |
| `cmd/result` | no | Matched to the command by `id`. |
| `config/current` | yes | The settings that are really in use. |

Rules:

- **Freshness.** A reading is live for 90 s (three missed telemetry messages). After that, or when the device is offline, the value stays on screen but is marked as the last known value, with its time.
- **Time.** The arrival time decides freshness. `ts` is used for display, and may be `null` when the device clock is not set.
- **Missing sensor.** `null` or `ok: false` shows "sensor error", never `0`. The outlet probe is optional: when it was never seen working, it is left out.
- **AC truth.** `ac.confirmed: false` means AURA knows what it sent, not what the AC did. The screen says so.
- **Compressor countdown.** Start from `compressor_wait_s` and count down on the screen. For a retained `state`, subtract the time since `ts` if `ts` is known. The countdown is only a display; the device decides.
- **Presence.** `leaving` is shown as "nobody detected, waiting", not as "empty".

## 7. AC commands

The dashboard asks, the device decides. The 3-minute rule and all other safety rules stay in the firmware.

1. The button is active only when the broker is connected **and** the device is online **and** no other command is waiting. For "on", the countdown must also be zero. "Off" is never blocked by the countdown.
2. Publish `ac_set` with only `power`, a new `id`, QoS 1, **retain off**.
3. Wait for `cmd/result` with that `id`, at most 10 s. Show success, or the reason in plain words with the time left. No answer: say that the result is unknown and show the state from the device.
4. The screen never changes the AC state by itself. It waits for `state`.

**No late commands.** An MQTT client library normally keeps messages while the connection is down and sends them after it reconnects. This was tested with MQTT.js 5.18 and Mosquitto: a command published while offline (QoS 0 and QoS 1), and a QoS 1 command that was on its way when the connection broke, all reached the device after the reconnect. For an AC that means "on" minutes after the press, maybe in an empty room. So:

- never publish a command while `connected` is false, and set `queueQoSZero: false`;
- when the connection closes, remove every waiting command from the client with `removeOutgoingMessage` and report it as "not sent". Tested: the device then receives nothing;
- both cases have automated tests against a real broker.

Settings are sent on `config`, **retained**, always with all three fields. The screen shows a change as done only when `config/current` has it. If two members change settings at once, the last one wins.

## 8. Login and accounts

- Wrong email or password: the broker refuses with code 5 (tested), the client stops retrying, and the login page says that the email or password is wrong. "Broker cannot be reached" is a different message.
- By default the login is kept for the browser tab (`sessionStorage`), so a refresh does not log out. Only with **"Remember this device"** it goes to `localStorage`. Logout removes both and closes the connection.
- The password is the member's **AURA password**, made for this only. Never an email or bank password.
- The MQTT client ID is random and does not contain the email.

## 9. Security

Reviewed with the client-side and messaging checklists of Cloudflare's `security-audit` skill.

| Risk | What we do |
|---|---|
| Somebody without an account opens the dashboard | The page is empty without a login. The broker refuses anonymous clients, on both ports. |
| A member account, or a stolen one, pretends to be the device | Broker access rules (below). A dashboard account may write only to `cmd` and `config`. |
| The device account is stolen from the ESP32 | It may use only its own `aura/<device_id>/` topics. |
| **EMQX allows everything that no rule forbids** ([source](https://docs.emqx.com/en/cloud/latest/deployments/default_authz.html)) | Add a last rule "All Users, topic `#`, Publish & Subscribe, Deny" before the first real use. Stage 3 may not start without this check. |
| Injected script reads the saved login | No third-party scripts, fonts and icons are in our own files, React escapes text, `dangerouslySetInnerHTML` is not used, and a strict Content-Security-Policy limits scripts to our own and connections to the broker. |
| A broken or hostile message | Every message is checked, with limits on length and numbers. |
| Another website frames the page and tricks a member into pressing the button | `frame-ancestors 'none'`. |
| Password read on the WiFi in stage 2 (`ws://` is not encrypted) | LAN only, on a home network with a password. Stage 2 uses **temporary passwords**; EMQX gets new ones. |
| Secrets in the public repository or in the built files | Everything that starts with `VITE_` ends up in the public files, so it only holds addresses. Real passwords, member emails, and the Mosquitto password file stay out of the repository. |
| A lost phone or a member who leaves | Delete the broker account **and** end its open connection: with Mosquitto, restart or reload it (tested: a reload drops the removed account); with EMQX, also disconnect the client in the console. |
| A bad npm package | Few dependencies, exact versions in the lockfile, `npm ci`, `npm audit` in CI, and GitHub Actions pinned to a commit. |

Broker access rules, tested on Mosquitto 2.0.18 with email usernames (a member who publishes fake telemetry is denied, a member command arrives):

```text
# device
user aura-01
topic write aura/aura-01/status
topic write aura/aura-01/telemetry
topic write aura/aura-01/state
topic write aura/aura-01/event
topic write aura/aura-01/cmd/result
topic write aura/aura-01/config/current
topic read aura/aura-01/cmd
topic read aura/aura-01/config

# one block per member
user member@example.com
topic read aura/#
topic write aura/+/cmd
topic write aura/+/config
```

**What this does not solve:** all members have the same rights, and the device cannot tell which member sent a command (`source` is only `app`). A per-member audit log needs way B.

Reviews: each dashboard PR gets one `security-audit` **diff review**. One full audit of the repository runs before the demo.

## 10. Tests

| Level | Tool | What |
|---|---|---|
| Unit | Vitest | Message checks (good, broken, missing, too long), reducer, freshness, countdown, button rules, broker address rules, every `reason` has a text |
| Integration | Vitest with the development broker | Login right and wrong, commands and answers, **no late command** in both cases, reconnect |
| Browser | Playwright (part 2) | Login to AC command on a phone size, both themes, keyboard only |
| CI | GitHub Actions, job `dashboard-ok` | Lint, types, unit and integration tests, build, `npm audit` for production packages |

## 11. Build order

1. **Part 1 (read-only):** project setup, contract, connection, login, live Room screen with events, simulated device and development broker, CI. It cannot send anything to the device.
2. **Part 2:** AC button with all answers, settings, browser tests, security diff review. This part sends commands, so Raden reviews it.
3. **Part 3:** test with the real device on Mosquitto.
4. **Part 4:** hosting, EMQX with TLS and the deny rule, PWA.
5. **Part 5:** Android APK and control without internet (ARCHITECTURE open decision 3).

## 12. Open

| # | Question | Owner |
|---|---|---|
| 1 | Control when the internet is down (FR-11): how the phone reaches the device. | Mufid |
| 2 | Hosting for stage 3: Vercel (proposed) or Cloudflare Pages. | Mufid |
| 3 | Light words such as "dim" or "bright" next to the lux value need limits measured in a real room. | Team |

## 13. Sources

- [SCHEMA.md](../specs/SCHEMA.md) v0.2, [PRD.md](../specs/PRD.md), [ARCHITECTURE.md](ARCHITECTURE.md)
- [MQTT.js README](https://github.com/mqttjs/MQTT.js/blob/main/README.md), [Vite server options](https://vite.dev/config/server-options), [Vite env variables](https://vite.dev/guide/env-and-mode)
- [EMQX Cloud default authorization](https://docs.emqx.com/en/cloud/latest/deployments/default_authz.html)
- Tests on 22 December 2026 with MQTT.js 5.18.0, Mosquitto 2.0.18, and Chromium
