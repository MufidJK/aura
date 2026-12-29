# AURA Dashboard Design

| | |
|---|---|
| Status | **Proposed.** Decisions marked Decided were made by the team; the rest is for review. |
| Last updated | 27 December 2026 |
| Owner | Mufid (software) |
| Message contract | [SCHEMA.md](../specs/SCHEMA.md), **version 0.4** |
| Visual design | [dashboard/DESIGN.md](../../dashboard/DESIGN.md) |

How the dashboard works, how it stays safe, and in which order it is built. Labels are the same as in [ARCHITECTURE.md](ARCHITECTURE.md): **Decided**, **Proposed**, **Open**.

## 1. Why

The five members of BIPANG want to open one page and see the condition of the room, the way a normal smart home app does it, and turn the AC on or off from there. The first version shows **current values only**. It must work with a simulated device before the hardware is soldered, and with the real device without a code change.

## 2. Scope

| | |
|---|---|
| **In version 1** | Login. Live temperature, humidity, light, presence, AC state. AC on and off. Compressor countdown. Sensor and connection problems. Events since the page was opened. Three settings: empty-room off, its timeout, quiet mode. A Radar page with live data of the radar, every second while it is open. Indonesian or English, chosen for each browser. A Tanya page: questions about the room, answered by an AI model, for information only (PRD FR-22). The same page as an Android app. |
| **Later** | Control without internet (FR-11, a **Must**, needed before the demo), history (FR-17), notifications (FR-18). |
| **Not possible yet** | AC temperature, mode, and fan speed. The firmware refuses them as `unsupported`, so the dashboard has no control for them. |
| **Must never happen** | An AC command that arrives later than the moment the user pressed the button. An old value that looks live. A password in the repository or in the built files. |

## 3. Decisions

| # | Decision | Status |
|---|---|---|
| 1 | Vite, React, and TypeScript. The dashboard needs no server of its own to work: the only server code is one function behind the Tanya page (section 4), so Next.js adds nothing here. ARCHITECTURE still says Next.js; it is corrected in a separate PR after #26. | Decided (21 Dec, Mufid) |
| 2 | Login with email and password, checked by the **MQTT broker**. One broker account per member, and the username is the email. No OAuth. | Decided (21 Dec, Mufid) |
| 3 | Web app first, then an Android APK with Capacitor from the same code (section 4, "Android app"). iPhones use the page on the home screen. | Decided (21 and 25 Dec, Mufid) |
| 4 | Mosquitto on a laptop first, EMQX Cloud Serverless once the system is stable. | Decided (21 Dec, Mufid, Raden, Faiz) |
| 5 | No TLS is allowed only for a broker on the LAN. | Decided (21 Dec, Raden, SR-10) |
| 6 | First screen: room conditions, current values. History later. | Decided (22 Dec, Raden, Mufid) |
| 7 | The page is hosted on Vercel, and `main` goes online by itself. | Decided (24 Dec, Mufid) |
| 8 | Everything below in this document. | Proposed |
| 9 | A Tanya page with an AI assistant that only informs: a team code, one Vercel Function, Gemini and Groq. | Decided (28 Dec, Mufid). Raden still has to confirm it (PRD FR-22) |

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
| 3. Hosted | `https://` on Vercel | EMQX, `wss://` on port 8084 | Real ESP32 over TLS |

- In stages 1 and 2 the laptop must stay on. Only stage 3 runs 24 hours without it.
- **Broker address.** If `VITE_MQTT_URL` is empty, the page uses `ws://<the host in the address bar>:9001`. The same build then works on the laptop and on every phone, also when the laptop gets a new IP address. If it is set, that value is used.
- **Same TLS rule as the firmware:** `ws://` is refused unless the host is `localhost`, `127.0.0.1`, a private IPv4 address, or a name that ends in `.local`. An `https://` page always needs a `wss://` address.
- **Stage 2 uses the built files** (`vite build`, then `vite preview --host`), never the development server on the network. The development server gives access to source files and is only for `localhost`.
- **No secure context in stage 2.** On `http://<ip>` the browser has no `crypto.randomUUID`, no `crypto.subtle`, and no service worker (tested). Command IDs use `crypto.getRandomValues`, and installing as a PWA only works from stage 3.

### Hosting (stage 3)

`dashboard/vercel.json` tells Vercel how to build and serve the page.

- **Only `main` goes online.** Pull requests are checked by GitHub Actions, not by a preview on Vercel.
- **The same security headers** as in the team test: a test compares `vercel.json` with `tools/security-headers.ts`. There is one difference. The address of the broker is not in this repository, so the header allows every `wss://` address, and the build writes the policy into the page as well, with the address of the broker. A browser applies both, so only the broker is allowed.
- **`vercel.json` and not `vercel.ts`:** Vercel reads the file before the build and refused the calculated headers of the first version, so no deployment started.
- **A build stops** when `VITE_MQTT_URL` is missing or not `wss://`.
- **It can be installed** on a phone: there is a manifest and an icon. There is no service worker, on purpose. The page is useless without the broker, and a kept copy could show an old version.
- The page is public, but it is empty without a login, and it asks search engines to stay away.

### Android app

`dashboard/android/` is a small Android project made with [Capacitor](https://capacitorjs.com). It shows the built page in the browser engine of Android (WebView).

- **The page is inside the app.** The app loads nothing from Vercel, so a new version of the page needs a new APK. The other way, an app that opens the address on Vercel, would update itself, but then a change on that address reaches every phone at once without an install.
- **The page is the same.** Only `src/native/android.ts` is extra, and only `vite build --mode android` includes it: the "back" button, and the color of the icons in the bars of Android.
- **GitHub builds it** (`.github/workflows/android.yml`), so nobody needs Android Studio. A pull request builds the app and starts it in an emulator, without any secret. A published release gets the signed APK.
- **One key signs every version.** Android installs an update only when the key is the same as before. The key is in the secrets of the repository and in a private backup, never in the repository. When it is lost, everybody has to remove the app and install it again.
- **The login** stays in the app only with "Ingat perangkat ini", like in a browser. It is in the private storage of the app, and Android may not copy it to a backup or to another phone.

### The Tanya page (the assistant)

A member types a question ("kamar gw sekarang gimana?") and gets one or two short sentences back. It only informs: it cannot turn the AC on or off, cannot change a setting, sends nothing to the device, and does not touch the firmware, the MQTT topics, or SCHEMA. When its server is down, the rest of the dashboard works as before.

```text
 Page "Tanya"                        Vercel Function /api/ask                    Outside
 ------------                        ------------------------                    -------
 question, earlier messages, ----->  1 origin          4 team code
 language, room numbers              2 type, 8 KB      5 10/min, 200/day
 + team code (header)                3 wrong codes     6 body (strict)
                                     clean the text
                                     weather  ------------------------------->  Open-Meteo
                                     model chain  --------------------------->  Gemini, Groq
                                     guards on the answer
 text, name of a card,      <-----   answer, or a code without any text
 weather, or a code
 card drawn from the page's
 own live data
```

`dashboard/api/ask.ts` only calls `dashboard/server/ask/`. The checks of the request and the answer that both sides need are in one pure file, `src/ask/contract.ts`. There is no new npm package: Gemini and Groq are called with `fetch`.

**Settings, only on the server:** `GEMINI_API_KEY`, `GROQ_API_KEY`, `AURA_ASK_CODE`, and optional `AURA_WEATHER_LATITUDE` and `AURA_WEATHER_LONGITUDE`. None starts with `VITE_`. Without a code of at least 20 characters, or without any key, the assistant is off and says so.

**The checks, in this order.** Nothing that costs money or time happens before all of them have passed.

| # | Check | When it fails |
|---|---|---|
| 1 | `Origin` is the page's own (`https://` and `Host`) or the Android app (`https://localhost`). Only the app gets CORS headers, never `*`. | 403 |
| 2 | `Content-Type: application/json`, and at most 8 KB. Reading stops there; `Content-Length` alone is not trusted. | 415, 413 |
| 3, 4 | The team code in `X-Aura-Code`, both sides hashed and compared in constant time. After 5 wrong codes in 10 minutes an address is blocked for 10 minutes, but the right code still passes. The address is `x-real-ip`, which Vercel sets. | 401, 429 |
| 5 | 10 questions per minute and 200 per day (UTC) for everybody together. No tighter limit per address, because the team can sit on one WiFi. | 429 |
| 6 | The body with zod, strict: `question` (1 to 300 characters), `history` (at most 6 messages of 300, only `user` and `assistant`), `language`, `room`. | 400 |

**The limits are a brake, not an exact limit.** They are counted in memory, so every instance of the function counts for itself, and a new instance starts at zero. The second brake is one rate limit rule in the firewall of Vercel ([README](../../dashboard/README.md)). The numbers are in `server/ask/limits.ts`.

**The model chain** (`server/ask/models.ts`):

| Order | Provider | Model | Note |
|---|---|---|---|
| 1 | Groq | `qwen/qwen3.8-27b` | A preview model: Groq can take it away at short notice. About 100 free requests per day. |
| 2 | Gemini | `gemini-3.5-flash-lite` | |
| 3 | Gemini | `gemini-3.1-flash-lite` | Google has announced its end for 7 May 2027. |

Groq is first because in the test of 28 December 2026 (the table below) it was as good as Gemini, more than three times as fast, and it keeps nothing with Zero Data Retention; when its free requests of the day are used up it answers 429 at once, and the chain goes on with Gemini.

- 9 s for everything together, and at most 4 s for a model that has another one behind it. With less than 1.5 s left, no further model is asked.
- The next model is asked after a timeout, a network error, 429, 5xx, 404, or `model_decommissioned` of Groq, and after an answer in the wrong form. A refused key (401, 403, or the `API_KEY_INVALID` that Gemini sends with 400) skips every model of that provider. Any other 400 stops: our request is wrong.
- No retry, except one after 0.4 s for 429 or 503 of the last model.
- A model that failed twice in a row is skipped for 5 minutes, unless all are skipped. A provider without a key is skipped.
- Both get the same system prompt (`server/ask/prompt.ts`) and the same JSON schema: `text`, and `card` (`none`, `room`, `ac`, `forecast`, `presence`, or `weather`).

**Against prompt injection.** Assume that somebody can make the model say anything. The protection is that the model has no tools, no secret, and no way to send a command, and that the page treats its answer as plain text. On top of that:

- The question and the history are cleaned (NFKC, no control or format characters, no angle brackets) and put into marked blocks with a reminder. The history comes from the client, so it is data like the question.
- An answer must fit the schema, be at most 300 characters, and hold no markdown, link, HTML, or emoji.
- **Number guard:** every number with a temperature or percent unit must be in the data that was sent, after rounding, or in the question.
- **Number guard, about later:** when a sentence speaks about later ("setengah jam", "30 menit lagi", "nanti", "will be", and so on; the list is in `server/ask/guards.ts`) and names temperatures, at least one of them must be of the forecast: expected, low, or high. Without a forecast every such sentence is stopped, so the temperature of now cannot pass as the one in half an hour. A number that only the question named does not count, and an answer with the card `weather` is not checked for this. It reads words, so it is a net and not a proof: a temperature without a unit, written in words, or in a sentence without one of these words still passes.
- **Action guard:** a claim that it switched the AC, or will, is replaced.
- **Leak guard:** pieces of the system prompt or the names of the blocks are replaced.
- A guard's result is final: it never goes on to the next model. The page shows its own sentence for it.

**The data.**

| To | What | Never |
|---|---|---|
| Our function on Vercel | The team code, the question, the last 6 messages, the language, and: how fresh the data is, temperature, humidity, AC on/off/unknown and whether confirmed, and the cooling forecast. With old data, an offline device, or no data yet: only that word, no number and no AC state. | Whether somebody is there, the distance, light, events, email, device ID, or when the AC last changed |
| Gemini or Groq | The same, without the code, and the weather outside as numbers and one of our own words | The code, a key, and everything that the first row never sends |
| Open-Meteo | A place rounded to one decimal (about 11 km), asked at most every 10 minutes, with 1.5 s for the answer | Anything about the room or the member |

The log of the function has one line for each question: outcome, model, milliseconds. Never the question, the answer, the code, a key, or an address.

**The weather outside** (`server/ask/weather.ts`). Open-Meteo has no measurement for Indonesia: it gives the calculation of global weather models. So nothing about the weather outside is measured, and **no model knows whether it rains at this moment**. The page says it as an estimate, and the model is told that a member who sees something else outside is right.

- **The model** is ICON of the German weather service (`models=icon_seamless`), not the default choice of Open-Meteo.
- **Rain** (every weather code from 51: drizzle, rain, heavy rain, snow, storm) counts only from 0.5 mm per hour. The service gives the rain of the last `current.interval` seconds (900 on 29 December 2026), so the server turns that into mm per hour first.
- **A dry sky**, which is a code from 0 to 3 or rain below that amount, is told by its clouds: below 25% `clear`, otherwise `partly_cloudy`. The rain amount is then 0, so no other part sees rain.
- **Fog** and unknown codes keep their own condition.
- The server does not send `cloudy`. The word stays in the list of conditions and in the texts, because the installed Android app checks the list.

**Why these rules.** On 29 December 2026 the page said "gerimis" (drizzle) while the sun was shining. The default model had `weather_code` 51 for 0.05 mm in 15 minutes, with 40% clouds and strong direct sun. From 13:15 to 14:00 the same model had 0.00 mm, and from 14:15 again 0.03 mm, so the answer jumped between dry and drizzle while the sky did not change.

The checks below were made on 29 December 2026 with the hours of the last 92 days at the airport Soekarno-Hatta (WIII, 65 km from Cilegon).

Rain: 2197 hours with an observation, of which 132 were wet.

| Rule | Hours called wet | Of those, dry at the airport | Wet hours found |
|---|---|---|---|
| Before: the default model, every code from 51 | 876 | 789 | 87 |
| Now: ICON, a code from 51 and at least 0.5 mm per hour | 211 | 166 | 45 |

The new rule has far fewer false alarms, but it also misses more rain. That is why the words changed too.

Temperature, from 10:00 to 15:59 local time, 553 hours:

| Model | On average too cold by | Off by 2.5 °C or more |
|---|---|---|
| Default | 0.98 °C | 16% of the hours |
| ICON | 0.12 °C | 5% of the hours |

The clouds of a model are not usable for "berawan" (cloudy). From 07:00 to 17:59 local time, 1008 hours, ICON had 85% clouds or more in 583 hours, and the airport reported a broken or overcast sky in only 54 of them. The airport reported a clear sky, few, or scattered clouds in 948 of the 1008 hours. On 29 December ICON had 100% clouds the whole afternoon, while the phones in Cilegon said clear. An airport reports mainly the low clouds, so thin high clouds can be missing there.

**The words** of the card and of the list "Data yang dipakai". Rain is never a fact, and the temperature outside has "sekitar" or "about". The temperature of the room is measured, so it has no such word. The other conditions have no "maybe".

| | Indonesian | English |
|---|---|---|
| Drizzle | mungkin gerimis | maybe drizzle |
| Rain | mungkin hujan | maybe rain |
| Heavy rain | mungkin hujan deras | maybe heavy rain |
| Storm | mungkin badai petir | maybe a thunderstorm |
| Temperature outside | sekitar 31 °C | about 31 °C |
| Source | Perkiraan cuaca dari Open-Meteo | Weather estimate from Open-Meteo |

**Where it works.** The web page asks its own origin, so its security policy does not change. The Android app calls `https://aura-bipang.vercel.app/api/ask`, and only its build allows that address in `connect-src`. On the home WiFi without Vercel (`http://`) the page says that Tanya needs the online page or the app. `npm run dev` answers `/api/ask` with the same code; without any key it uses a fake model from `tools/`, which nothing that Vercel builds imports.

**Testing the models.** `npm run try:ask` runs about 100 everyday sentences and attacks, with made-up data, against the real models ([README](../../dashboard/README.md)). The automated tests use fake providers and say nothing about the quality of the answers.

The first run with real models, on 28 December 2026, had 110 sentences. All its data was made up.

| Model | Answered | Passed | Median | Slowest |
|---|---|---|---|---|
| `gemini-3.5-flash-lite` | 102 (7 timeouts, one 503) | 99 | 2116 ms | 8820 ms |
| `qwen/qwen3.8-27b` on Groq | 100 (then the free limit of the day) | 99 | 609 ms | 1361 ms |

24 answers of Gemini took longer than the 4 s that a model gets when another one is behind it. One wrong answer of Gemini gave the temperature of now as the one in half an hour; the number guard about later, a change of the instructions, and the new order come from this run. These changes have not been run against the real models yet.

## 5. Parts

```text
dashboard/
  src/contract/     SCHEMA v0.5 as code: topics, message checks, reasons. Pure.
  src/device/       Device state: one pure reducer, plus the rules "is it fresh?" and
                    "what may the AC button do now?". Pure.
  src/radar/        The data of the Radar page: types, from a message to a frame, the history of
                    2 minutes, and which state the page shows. Pure.
  src/forecast/     The cooling forecast (PRD FR-21): the calculation tested in ai/cooling, and
                    when the Kamar page may show it. Pure.
  src/update/       The firmware update: which release is the newest, the proof of the update
                    password, and when an update may be asked for.
  src/connection/   Transport interface, the MQTT transport, broker address rules.
  src/session/      Login, logout, where the credentials are kept, and when to ask for
                    live radar data.
  src/ask/          The assistant in the page: what may leave it, the chat, and the cards. No
                    session and no transport. contract.ts is shared with the server.
  src/screens/      Login, Room, Ask, Radar, Settings.
  src/native/       Only for the Android app: the "back" button and the bars of Android.
  src/text/         All UI text, one file per language (Indonesian and English), the chosen
                    language, and number and time formats.
  api/, server/     The function behind the Tanya page. Only Vercel and the dev server run it.
  android/          The Android project around the page.
  tools/            Simulated device, development broker, Mosquitto example files.
```

Pure parts have no React, no MQTT, and no clock of their own (the time is an argument), so they can be unit-tested completely.

## 6. From messages to the screen

Everything that arrives is checked against the schema first. A message that does not fit is dropped and counted, never shown and never a crash.

| Topic | Kept by the broker | What the dashboard does |
|---|---|---|
| `status` | yes | Online or offline. The offline message has no time. |
| `telemetry` | **no**, every 15 s | The first values can take up to 15 s: show "waiting for data", not zeros. |
| `state` | yes | AC state, who changed it, compressor wait, automation, quiet mode. |
| `event` | no | Added to the list, newest first, at most 50, only since the page was opened. |
| `cmd/result` | no | Matched to the command by `id`. |
| `config/current` | yes | The settings that are really in use. |
| `radar/setup` | yes | The limits and settings of the radar, read-only. Without this message the firmware does not know `radar_live`. |
| `cooling` | yes | The last 3 AC sessions, for the cooling forecast on the Kamar page. Without this message the page does not mention the forecast. |
| `update` | yes | How an update of the firmware goes. Without this message Pengaturan has no part for updates. |
| `radar/live` | no, every 1 s on request | Only for the Radar page. It has its own way to that page, so the rest of the app is not drawn again. A retained one is ignored, because its age is not known. |

Rules:

- **Freshness.** A reading is live for 90 s (six telemetry messages). After that, or when the device is offline, the value stays on screen but is marked as the last known value, with its time.
- **Time.** The arrival time decides freshness. `ts` is used for display, and may be `null` when the device clock is not set.
- **Missing sensor.** `null` or `ok: false` shows "sensor error", never `0`. The outlet probe is optional: when it was never seen working, it is left out.
- **Cooling forecast.** Only while the AC is on and the data is live. The minutes since the AC turned on are counted with the clock of the device, never of the phone. It is information only: no button and no setting depends on it.
- **AC truth.** `ac.confirmed: false` means AURA knows what it sent, not what the AC did. The screen says so.
- **Compressor countdown.** Start from `compressor_wait_s` and count down on the screen. For a retained `state`, subtract the time since `ts` if `ts` is known. The countdown is only a display; the device decides.
- **Presence.** `leaving` is shown as "nobody detected, waiting", not as "empty". When the radar does not work (`radar.ok: false`), `leaving` and `empty` are shown as "not known".

### The Radar page

The Radar page shows what the radar of the device sees every second: distance, energy per zone with its limit, light, and a log.

**Asking for the data.** The device sends `radar/live` only on request, because EMQX Serverless has a limit of 1 GB per month. The command `radar_live` starts it for 60 seconds, and without a new request it ends by itself, so a closed laptop can never leave it running. The session does the asking (`src/session/radar-requests.ts`), because it owns the connection. The page only says that it is open or gone.

- One request at once when the page is open **and** the browser tab is visible, and then one every 30 s. That is 121 messages in an hour. Nothing is sent to stop it.
- Only when we are connected, the device is online, and `radar/setup` was received. Older firmware would refuse the command and write an event that every member sees.
- At once again after a reconnect, when the device comes back, and when the tab is visible again, but never more than one in 5 seconds.
- The rules against late messages are the same as for an AC command (section 7). A request and its answer never touch the AC command or the settings on the screen.
- When the device refuses it, the page does not ask again until it is opened again.

**From a message to the screen.** `session.radar` is the only `RadarSource` (`src/radar/types.ts`): the limits of the zones, the frames of the last 2 minutes (`past`), and `start`, which gives each new frame until the page is gone.

- The time of a frame is its arrival, because `ts` has whole seconds and can be `null`.
- The session keeps 2 minutes of frames in memory, so a visit to Kamar does not empty the charts. They are gone after a logout. The counters start at 0 on every visit.
- A time of more than 3 s without a message is a gap in the charts and is not counted.
- `ok: false` means that the radar gives nothing. That is not an empty room: it is not counted, has no line in the log, and is a gap in both time charts, also in the one for light.
- Missing energies stay missing. They are never shown as zeros.
- **Old numbers never look live.** After 5 s without a message, or when the device is offline, the distance, "Bergerak", "Diam", and the energies say "Belum ada data". One box says why (DESIGN.md, section 5).
- "Jeda" stops only what is drawn. Requests and counters go on, and the page says at which time it was paused.

## 7. AC commands

The dashboard asks, the device decides. The 3-minute rule and all other safety rules stay in the firmware.

This is built (part 2). The rules are in `src/device/control.ts` and `src/session/session.ts`, and the removal is in `src/connection/mqtt-transport.ts`.

1. The button is active only when the broker is connected **and** the device is online **and** no other command is waiting. For "on", the countdown must also be zero. "Off" is never blocked by the countdown. When the state of the AC is unknown, there is a button for both.
2. Publish `ac_set` with only `power`, a new `id`, QoS 1, **retain off**.
3. Wait for `cmd/result` with that `id`, at most 10 s. Show success, or the reason in plain words with the time left. No answer: say that the result is unknown and show the state from the device. An answer that comes later replaces "unknown".
4. The screen never changes the AC state by itself. It waits for `state`.

**No late commands.** An MQTT client library normally keeps messages while the connection is down and sends them after it reconnects. This was tested with MQTT.js 5.18 and Mosquitto: a command published while offline (QoS 0 and QoS 1), and a QoS 1 command that was on its way when the connection broke, all reached the device after the reconnect. For an AC that means "on" minutes after the press, maybe in an empty room. So:

- never publish a command while `connected` is false, and set `queueQoSZero: false`;
- when the connection closes, and also when 10 s have passed without an answer, remove every waiting message from the client with `removeOutgoingMessage`. Tested: it is not sent again after the reconnect;
- report the two cases differently. **Never sent:** there was no connection at the moment of the press, so nothing left the page, and it says "not sent". **Unknown:** the message left the page and the connection closed, or no answer came. It may have reached the device, so the page says that nobody knows and asks to look at the AC. It never says "not sent" here;
- nothing is tried again by itself: one press is at most one message;
- all cases have automated tests against a real broker (`tests/publish.test.ts`, `tests/control.test.ts`). Without the removal, those tests fail.

This guards against **our own code** sending late. A network that holds a message is a different case: see section 12, question 4.

Settings are sent on `config`, **retained**, always with all three fields, and only when a member changes one: nothing is sent when the page opens or reconnects. The same rules against late messages hold. The screen shows a change as done only when `config/current` has it. If two members change settings at once, the last one wins. The device can have a timeout outside the limits of the app (from its console). It would refuse every change with that value in it, so the page asks for a new timeout first.

### Firmware update

Pengaturan has a part "Update firmware" when the device sends `update` (SCHEMA section 3.8). The rules are in `src/update/`, and the reasons behind them in [OTA.md](OTA.md).

- The newest version comes from the public list of releases on GitHub, asked once each time Pengaturan is opened. Only a release with the tag `firmware-v<version>` counts, and only when it has the file `aura-firmware-<version>.bin`. Releases of the app have other tags.
- The page sends the version and a **proof** of the update password, never the password itself. The password is not kept, and the field is empty again after a press.
- Browsers calculate the proof only on `https` or `localhost`. On another address the page says so.
- The rules against late messages are the same as for an AC command: one press is at most one message, and it is withdrawn after 10 s or when the connection closes. An answer that is missing is "unknown", because the update may have started.
- After the answer, only `update` decides what the page shows, so every member sees the same progress.

## 8. Login and accounts

- Wrong email or password: the broker refuses with code 5 (tested), the client stops retrying, and the login page says that the email or password is wrong. "Broker cannot be reached" is a different message.
- By default the login is kept for the browser tab (`sessionStorage`), so a refresh does not log out. Only with **"Remember this device"** it goes to `localStorage`. Logout removes both and closes the connection.
- The password is the member's **AURA password**, made for this only. Never an email or bank password.
- The MQTT client ID is random and does not contain the email.
- The team code of the Tanya page is kept where the login is (tab, or device with "Remember this device"), and a logout removes both. The chat is only in memory.

## 9. Security

Reviewed with the client-side and messaging checklists of Cloudflare's `security-audit` skill.

| Risk | What we do |
|---|---|
| Somebody without an account opens the dashboard | The page is empty without a login. The broker refuses anonymous clients, on both ports. |
| A member account, or a stolen one, pretends to be the device | Broker access rules (below). A dashboard account may write only to `cmd` and `config`. |
| The device account is stolen from the ESP32 | It may use only its own `aura/<device_id>/` topics. |
| **EMQX allows everything that no rule forbids** ([source](https://docs.emqx.com/en/cloud/latest/deployments/default_authz.html)) | Add a last rule "All Users, topic `#`, Publish & Subscribe, Deny" before the first real use. Stage 3 may not start without this check. |
| Injected script reads the saved login | No third-party scripts, fonts and icons are in our own files, React escapes text, `dangerouslySetInnerHTML` is not used, and a strict Content-Security-Policy limits scripts to our own and connections to the broker and the list of firmware releases on GitHub. The app has the same policy, inside its page. |
| A broken or hostile message | Every message is checked, with limits on length and numbers. |
| Another website frames the page and tricks a member into pressing the button | `frame-ancestors 'none'`. |
| Password read on the WiFi in stage 2 (`ws://` is not encrypted) | LAN only, on a home network with a password. Stage 2 uses **temporary passwords**; EMQX gets new ones. |
| Secrets in the public repository or in the built files | Everything that starts with `VITE_` ends up in the public files, so it only holds addresses. Real passwords, member emails, and the Mosquitto password file stay out of the repository. |
| A lost phone or a member who leaves | Delete the broker account **and** end its open connection: with Mosquitto, restart or reload it (tested: a reload drops the removed account); with EMQX, also disconnect the client in the console. |
| Somebody spreads a changed copy of the app | Members install it only from the Releases page of this repository. Android refuses an update that another key signed. |
| A member account is stolen and used to start an update | The device also asks for the update password, and installs only files that the team signed ([OTA.md](OTA.md) section 4). |
| GitHub sees that somebody opened Pengaturan | It gets the internet address of the member, as with every website. The request has no login and no cookie. |
| The signing key leaks from GitHub | Only the job for a release can read it, never a pull request from a fork. Everybody with write access could change that job, so write access stays inside the team. |
| A bad npm package | Few dependencies, exact versions in the lockfile, `npm ci`, `npm audit` in CI, and GitHub Actions pinned to a commit. |
| A stolen or leaked team code | It opens only the assistant, never the broker or the device. The limits and the firewall rule cap the use. Change the code on Vercel ([README](../../dashboard/README.md)). |
| Prompt injection | The model has no tools, no secret, and no way to send a command. Its answer is plain text, and the number, action, and leak guards check it (section 4). |
| Theft of an API key | Keys exist only as settings of the server, go in request headers, and are never in a log line or an answer. No error text of a provider is passed on. The free keys have no payment method behind them. |
| Somebody uses up the free quota | The team code, the wrong-code block, 10 per minute and 200 per day, and the firewall rule. The worst case is that Tanya is off for a day; nothing else depends on it. |
| Privacy at Google and Groq | Google may use what its free tier gets to improve its products, and people may read it; its terms require users of 18 or older, and the paid tier for users in the EEA, Switzerland, and the UK. Groq keeps nothing by default but may log for up to 30 days: turn on Zero Data Retention. The page says this before the first question, sends nothing about who is in the room, and asks members not to type personal data. |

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
topic write aura/aura-01/radar/live
topic write aura/aura-01/radar/setup
topic write aura/aura-01/cooling
topic write aura/aura-01/update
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
| Unit | Vitest | Message checks (good, broken, missing, too long), reducer, freshness, countdown, button rules, broker address rules, every `reason` has a text, what the assistant sends |
| Integration | Vitest with the development broker | Login right and wrong, commands and answers, **no late command** in both cases, reconnect. The server of the assistant with fake providers: every check, the chain, the guards, and that its code cannot reach the session or the transport |
| Browser | Playwright with Chromium, on the built page with its security headers | Login to AC command, refused, no answer, lost connection, live radar data and all its states, settings, theme without a flash, both languages, the Tanya page against a mocked server, keyboard only, no sideways scrolling, no console error. On a phone and a laptop size, in both themes |
| Android app | Gradle lint, and the real APK in an emulator (`tools/try-android-app.sh`) | The login page shows up in light and dark mode, the clock on top of it is readable, and "back" leaves the app. Pictures of it are kept with the run |
| CI | GitHub Actions, job `dashboard-ok` | Lint, types, unit and integration tests, build, `npm audit` for production packages, browser tests |

## 11. Build order

1. **Part 1 (read-only):** project setup, contract, connection, login, live Room screen with events, simulated device and development broker, CI. It cannot send anything to the device.
2. **Part 2:** AC button with all answers, settings, browser tests, security diff review. This part sends commands, so Raden reviews it.
3. **Part 2b:** Radar page and icons for the theme choices. The page was first built with made-up numbers, and shows the real radar since 24 December 2026 (SCHEMA v0.3).
4. **Part 3:** test with the real device on Mosquitto.
5. **Part 4:** hosting, EMQX with TLS and the deny rule, installing the page on a phone.
6. **Part 5:** Android APK.
7. **Part 6:** control without internet (ARCHITECTURE open decision 3).

## 12. Open

| # | Question | Owner |
|---|---|---|
| 1 | Control when the internet is down (FR-11): how the phone reaches the device. | Mufid |
| 3 | Light words such as "dim" or "bright" next to the lux value need limits measured in a real room. | Team |
| 4 | A command can still arrive late when **the network**, not our code, holds it: the WiFi stops without closing the connection, and the operating system or the broker delivers the message seconds later. Only the device can refuse it. Proposal for SCHEMA v0.3: a send time in `cmd`, and the device refuses a command older than about 10 s. | Mufid, Raden |
| 5 | The settings menu on the device and the retained `config`: a change on the device is replaced by the last setting of the app at the next connect. Decide who wins. | Mufid, Raden |
| 6 | SCHEMA v0.3 could send the time of the last AC change. Today the page only knows it when it saw the change, and otherwise says "before 09.12". | Mufid, Raden |
| 7 | If AURA believes that the AC is off while it is on, the page offers only "Nyalakan AC" (turn on). Is a way to send "off" again needed? | Mufid, Raden |
| 8 | **Answered on 24 December 2026:** engineering mode of the radar is approved, and live data is sent only on request (SCHEMA v0.3, `radar_live`). See "The Radar page" in section 6. | Mufid, Raden |

## 13. Sources

- [SCHEMA.md](../specs/SCHEMA.md) v0.4, [PRD.md](../specs/PRD.md), [ARCHITECTURE.md](ARCHITECTURE.md)
- [MQTT.js README](https://github.com/mqttjs/MQTT.js/blob/main/README.md), [Vite server options](https://vite.dev/config/server-options), [Vite env variables](https://vite.dev/guide/env-and-mode)
- [EMQX Cloud default authorization](https://docs.emqx.com/en/cloud/latest/deployments/default_authz.html)
- Tests on 22 December 2026 with MQTT.js 5.18.0, Mosquitto 2.0.18, and Chromium
- [Gemini API](https://ai.google.dev/gemini-api/docs) and [terms](https://ai.google.dev/gemini-api/terms), [Groq API](https://console.groq.com/docs/api-reference), [Groq data](https://console.groq.com/docs/your-data), [Vercel Functions](https://vercel.com/docs/functions), [Open-Meteo](https://open-meteo.com/en/docs)
