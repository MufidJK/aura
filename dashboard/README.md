# dashboard/

App to monitor the condition of the room and control the AC from a phone, over the internet or over local WiFi.

This is **part 2b** and the first stage of the assistant: login, and four pages.

- **Kamar** (room): temperature, humidity, light, presence, the state of the AC, what happened since the page was opened, and the button that turns the AC on or off. While the AC is on, also the forecast of the temperature in 30 minutes. It needs firmware with SCHEMA v0.4, which does not exist yet: today only the simulated device sends what it needs.
- **Tanya** (ask): questions about the room, the AC, the forecast, and the weather, answered in one or two sentences by an AI model. It only informs: it cannot switch the AC or change a setting. It needs a team code and a server ([The page Tanya](#the-page-tanya)).
- **Radar**: distance, energy per zone, light, and a log, every second, from the radar of the device. The device sends this only while somebody has the page open. It needs firmware with SCHEMA v0.3: with older firmware the page says "Alat perlu diperbarui".
- **Pengaturan** (settings): automatic off, its waiting time, and quiet mode for everybody; the theme for this browser; and log out.

It works with a simulated device. An AC command is never kept and sent later: see section 7 of the design.

- How it works and stays safe: [docs/design/DASHBOARD.md](../docs/design/DASHBOARD.md)
- How it looks and what it says: [DESIGN.md](DESIGN.md)
- The messages: SCHEMA **version 0.4** ([docs/specs/SCHEMA.md](../docs/specs/SCHEMA.md))

## Rules

- Put secrets (broker URL, passwords, API keys) in `.env`, which is **not committed**. Only commit `.env.example`. See [SECURITY.md](../SECURITY.md).
- Everything in `.env` that starts with `VITE_` ends up in the public files of the page. A password never belongs there: members type it on the login page.
- `node_modules/` and build folders are already ignored.
- Maintainer: Mufid.

## Requirements

[Node.js](https://nodejs.org) 24.15 or newer in the 24 line, or 22.22.2 or newer in the 22 line. Check it with `node -v`.

## First start

Everything runs on your own laptop. Use three terminals, all in the folder `dashboard/`:

```bash
npm ci                          # once, and again when package-lock.json has changed

npm run dev:broker              # terminal 1: development broker
npm run dev:device -- --fast    # terminal 2: simulated device, a new reading every 3 s
npm run dev                     # terminal 3: the page
```

Open <http://localhost:5173> and log in with the example account that the broker prints. The simulated device prints its keys: change the presence, break a sensor, turn the AC on and off, or lose the connection, and watch the page. These keys test the answers to the page:

| Key | What it does |
|---|---|
| `i` | The device has forgotten the remote codes of the AC, so it refuses every AC command. Again: it knows them. |
| `n` | The device receives everything and stays silent. Again: it answers. |
| `1`, `2`, `3` | The settings menu on the device: automatic off, the next waiting time, quiet mode |
| `4` | A waiting time of 2 minutes. Only the console of the device allows it, so the page asks for a new one. |

These keys are for the Radar page:

| Key | What it does |
|---|---|
| `r` | The radar gives nothing ("Radar bermasalah"). Again: it works. |
| `z` | The radar does not say the energy per zone. Again: it does. |
| `p` | The cooling forecast, the next situation: still learning the room, the first 10 minutes, a forecast at minute 20 and at minute 59. |
| `v` | Old firmware, which does not know live radar data and sends nothing for the forecast. A page that is already open asks once and is refused, a page that is opened later does not ask. Again: new firmware. |

The temperature of the simulated device follows the AC: it falls while the AC is on and rises while it is off. **This room is made up, for tests only.** It proves nothing about how a real room cools or how good the forecast is.

The development broker and its accounts can only be reached from your own laptop. If it says that a port is busy, Mosquitto is probably running.

To change the device ID or the broker address, copy `.env.example` to `.env`.

## Team test on the home WiFi (Windows)

One laptop runs Mosquitto and the page. The phones and laptops of the others open it over the same WiFi.

> **Nothing is encrypted in this test.** Anybody on the WiFi can read the passwords. Use a home network with a password, never a public one, and **temporary passwords** that you use nowhere else and throw away after the test.

1. **Install Mosquitto** and stop the service that it starts, because it uses the same port. In PowerShell **as administrator**:

   ```powershell
   winget install --id EclipseFoundation.Mosquitto
   Stop-Service mosquitto
   Set-Service mosquitto -StartupType Manual
   ```

2. **Make a folder outside the repository** and copy the example files. In a normal PowerShell, in the folder `dashboard/`:

   ```powershell
   mkdir C:\aura-broker
   copy tools\mosquitto\mosquitto.conf.example C:\aura-broker\mosquitto.conf
   copy tools\mosquitto\acl.example.txt C:\aura-broker\acl.txt
   ```

   In `C:\aura-broker\acl.txt`, make one block per member and replace `member@example.com` with the email of that member. This file and the password file never go into the repository.

3. **Make one account per member, and one for the device.** The names must be the same as in `acl.txt`. Each command asks for the password. `-c` makes a new file, so use it only the first time:

   ```powershell
   cd "C:\Program Files\mosquitto"
   .\mosquitto_passwd.exe -c C:\aura-broker\passwords.txt aura-01
   .\mosquitto_passwd.exe C:\aura-broker\passwords.txt member@example.com
   ```

4. **Open the Windows Firewall for private networks only.** Check in Settings > Network & internet that your WiFi is a *Private network*. Then, as administrator:

   ```powershell
   New-NetFirewallRule -DisplayName "AURA team test" -Direction Inbound -Action Allow -Protocol TCP -LocalPort 9001,1883,4173 -Profile Private
   ```

   If Windows asks about Mosquitto or Node.js, allow **private** networks only.

5. **Start the broker**, and leave the window open:

   ```powershell
   & "C:\Program Files\mosquitto\mosquitto.exe" -c C:\aura-broker\mosquitto.conf -v
   ```

6. **Start the simulated device** in a new window, in the folder `dashboard/`. Skip this step when the real device is on:

   ```powershell
   $env:AURA_MQTT_PASSWORD = Read-Host "Password of aura-01"
   npm run dev:device
   ```

7. **Find the address of the laptop.** Run `ipconfig` and look for the IPv4 address of the WiFi adapter, for example `192.168.x.y`.

8. **Build and serve the page.** `VITE_MQTT_URL` must be empty, or there must be no `.env`:

   ```powershell
   npm run build
   npm run serve:lan
   ```

9. **Open `http://192.168.x.y:4173`** on every phone and laptop, with the address of step 7, and log in.

Never put the development server (`npm run dev`) on the network: it gives access to the source files.

**After the test:** stop the windows with Ctrl+C and remove the firewall rule, as administrator:

```powershell
Remove-NetFirewallRule -DisplayName "AURA team test"
```

To remove a member, delete the account with `mosquitto_passwd.exe -D C:\aura-broker\passwords.txt member@example.com` and restart Mosquitto. A restart also ends a connection that is still open.

## Online (Vercel)

A merge to `main` puts the page online. Vercel reads `vercel.json`. Settings of the Vercel project:

| Setting | Value |
|---|---|
| Root Directory | `dashboard` |
| Environment variable `VITE_MQTT_URL` (Production) | The `wss://` address of the broker, the same as in `.env` |
| Environment variable `VITE_AURA_DEVICE_ID` (Production) | `aura-01` |

After a change of a variable, deploy again: the values are a part of the built files.

Before the first deploy, check the last access rule of EMQX (All Users, `#`, Deny) and replace every temporary password. See section 9 of the design.

To install it on a phone, open the page and choose "Add to Home screen" in the menu of the browser (Android) or in the share menu (iPhone). Choose "Ingat perangkat ini" at the login, or the phone asks again every time.

## The page Tanya

The assistant runs in one Vercel Function, `api/ask.ts`. How it works and what it sends: section 4 of the design.

**Settings on Vercel** (Project > Settings > Environment Variables). Add each for **Production** only, with the type **Secret** (older pages call it "Sensitive"), so nobody can read it back. Then deploy again.

| Variable | Value |
|---|---|
| `GEMINI_API_KEY` | From <https://aistudio.google.com/apikey> |
| `GROQ_API_KEY` | From <https://console.groq.com/keys> |
| `AURA_ASK_CODE` | The team code, at least 20 random characters |
| `AURA_WEATHER_LATITUDE`, `AURA_WEATHER_LONGITUDE` | Optional. A place near the room. The server rounds it to one decimal (about 11 km) before it asks for the weather. Never write an exact home location into the repository. |

One key is enough, two are better. Without the code or without a key the page says that Tanya is off.

- **Groq:** turn on **Zero Data Retention** in the [data controls](https://console.groq.com/settings/data-controls).
- **Google:** the [terms of the Gemini API](https://ai.google.dev/gemini-api/terms) allow only users of 18 or older, and on the free tier Google may use what is sent, and people may read it.

**Make a team code**, and give it to the members privately, never in a public chat or in the repository:

```bash
node -e "console.log(require('node:crypto').randomBytes(24).toString('base64url'))"
```

**Change it** when it may have leaked or a member leaves: replace `AURA_ASK_CODE` on Vercel and deploy again. The old code stops working, and every member is asked for the new one.

**Add the firewall rule**, the second brake next to the limits of the function: in the Vercel project, open **Firewall** and add one custom rule. When *Request Path* equals `/api/ask`, then *Rate Limit*: a window of 60 seconds, 30 requests, per *IP Address*. Publish the change.

**On a laptop:** `npm run dev` answers `/api/ask` with the same code, with the settings of `.env`. Without any key it uses a fake model and prints a team code for it in the terminal.

**Try the real models** with about 100 everyday sentences and attacks, all with made-up data. It reads the keys from `.env` and never prints them:

```bash
npm run try:ask                                  # the chain, as the server runs it
npm run try:ask -- --each                        # every model alone
npm run try:ask -- --model=qwen/qwen3.8-27b      # one model alone
npm run try:ask -- --again                       # forget the earlier results
```

It waits between two questions for the free limits and keeps each result in `.try-ask.json` (ignored by git). A sentence is asked again when it or the instructions of the models have changed. Groq allows about 100 free requests per day, fewer than there are sentences: the chain goes on with Gemini for the rest, and a run of Groq alone goes on when you start it again the next day. It prints for each model how many passed, the times, and the failures. Read the failures before you change the prompt: some are a sentence of the test that expects too much.

## Android app

The same dashboard as an APK, made with [Capacitor](https://capacitorjs.com). How it works: section 4 of the design.

**Install it:** open the [Releases](https://github.com/MufidJK/aura/releases) page of this repository on the phone, download `aura-<version>.apk`, open it, and allow the browser to install apps when Android asks. Install a newer version over the old one. Choose "Ingat perangkat ini" at the login, or the app asks again after it was closed. An iPhone cannot install an APK: use "Add to Home screen" (above).

**Make a new version:** publish a release with a new tag, for example `v0.1.0-beta.2`. The workflow `android` builds the APK, signs it, and adds it to the release after a few minutes. For a test without a release, use "Run workflow" on the page of the workflow: the APK is then at the bottom of the page of the run.

**Set it up (once, by the maintainer):**

1. Make the signing key in a new folder **outside** the repository. This needs OpenSSL, which is a part of Git for Windows:

   ```powershell
   npm run android:key -- C:\aura-key
   ```

2. On GitHub, open Settings > Secrets and variables > Actions, and add three repository secrets:

   | Name | Value |
   |---|---|
   | `AURA_KEYSTORE_BASE64` | The text in `AURA_KEYSTORE_BASE64.txt` |
   | `AURA_KEYSTORE_PASSWORD` | The text in `AURA_KEYSTORE_PASSWORD.txt` |
   | `VITE_MQTT_URL` | The `wss://` address of the broker, the same as in `.env` |

3. Copy the folder to a private place that is not this laptop. **Without this key no update can be installed over the old app.** Never send it in a chat.

**Build it on a laptop (not needed):** with Node.js 24, Java 21, and the Android SDK, and the broker address in `.env`:

```bash
npm run build:android
cd android && sh ./gradlew assembleRelease
```

The APK is in `android/app/build/outputs/apk/release/`. A debug key signs it, so it cannot replace the app from the Releases page.

`capacitor.build.gradle` and `capacitor.settings.gradle` are generated: do not edit them. To update Capacitor, update all `@capacitor/` packages together and follow its [upgrade guide](https://capacitorjs.com/docs/updating).

## Record a room (for the forecast test)

`record:room` saves the room temperature that AURA already sends, to test the cooling forecast in one real bedroom ([the test](../ai/cooling/ROOM_TEST_PLAN.md), [the page for the helpers](../ai/cooling/ROOM_TEST_GUIDE.md)). It only listens: it never publishes. It takes the broker and the device from the same settings as the page (`.env`), asks for the email and password of a dashboard account, and writes them nowhere.

```powershell
npm run record:room -- --out C:\aura-room-data             # stop with Ctrl+C
npm run record:ac -- --out C:\aura-room-data on 21:05      # a time that the device did not notice
npm run record:ac -- --out C:\aura-room-data off 23:30 --day 2026-12-26
```

- `--out` is a folder **outside** the repository: it is data from somebody's bedroom. One file per day, one line per record.
- Saved: time received, the time of the device, temperature, humidity, whether the sensor works, AC power and who changed it, online or offline. **Never** presence, radar, light, WiFi names, or the login.
- The password prompt needs a terminal that can hide it. Use PowerShell: in the separate Git Bash window it may refuse to start.
- To try it on this laptop with the development broker while `.env` names another one: `$env:VITE_MQTT_URL = "ws://127.0.0.1:9001"`, and `Remove-Item Env:VITE_MQTT_URL` afterwards.

## Checks

| Command | What it does |
|---|---|
| `npm run lint` | Linter (oxlint). A warning is an error. |
| `npm run typecheck` | TypeScript |
| `npm test` | Unit, screen, and integration tests. The integration tests start their own broker on free ports. |
| `npm run build` | Types and the files for the browser, in `dist/` |
| `npm run test:e2e` | The built page in Chromium, with its own broker and simulated device. It can run next to the three terminals above. |

The tests of the whole room test (`tests/room-run.test.ts`) also run the scoring of `ai/cooling`. They are skipped without its Python: see [ai/cooling](../ai/cooling/README.md), or set `AURA_PYTHON`.

`npm run test:e2e` needs the browser that belongs to this Playwright version. Install it once, and again when Playwright is updated:

```bash
npx playwright install chromium
```

When a browser test fails, a screenshot is in `node_modules/.e2e/results/`.

The same checks run on every pull request (`.github/workflows/dashboard.yml`). Another workflow builds the Android app and starts it in an emulator (`.github/workflows/android.yml`): the pictures of the app are at the bottom of the page of the run.

## Folders

| Folder | Content |
|---|---|
| `src/contract/` | SCHEMA v0.5 as code: topics and message checks. No React, no MQTT. |
| `src/device/` | The state of the device, and the rules for what the screen may show. No React, no MQTT, no clock of its own. |
| `src/radar/` | The data of the Radar page: from a message to a frame, the history of the last 2 minutes, and which state the page shows. No React, no MQTT. |
| `src/forecast/` | The calculation of the cooling forecast (PRD FR-21), a copy of `ai/cooling/forecast.json`, and when the Kamar page may show it. A test compares the first two with [ai/cooling](../ai/cooling/README.md). |
| `src/update/` | The firmware update: the newest release on GitHub, the proof of the update password, and when an update may be asked for |
| `src/connection/` | Broker address rules, and the only code of the page that knows MQTT |
| `src/session/` | Login, logout, where the login is kept, and when to ask for live radar data |
| `src/ask/` | The assistant in the page: what may leave it, the chat, the cards, and the checks shared with the server. No session and no transport. |
| `api/`, `server/ask/` | The function behind the page Tanya: checks, limits, model chain, guards, weather |
| `src/screens/`, `src/components/` | Login, Kamar, Tanya, Radar, and Pengaturan. The charts are in `src/components/radar/`. |
| `src/navigation.ts`, `src/theme.ts`, `public/theme.js` | Which page the address shows, and the theme. `theme.js` sets the saved theme before the first paint. |
| `src/native/` | The few things that only the Android app needs |
| `src/text/` | All UI text, one file per language (Indonesian and English), and number and time formats |
| `tests/` | Integration tests with a real broker |
| `e2e/` | Browser tests |
| `android/` | The Android project around the page (Capacitor) |
| `tools/` | Development broker, simulated device, room recorder, Mosquitto example files, security headers, signing key and emulator check of the Android app, the assistant for `npm run dev` with its fake model, and `try:ask` |

## Not built yet

- Test with the real device (part 3)
- The cooling forecast (FR-21) with the real device: the firmware does not send the last 3 AC sessions yet
- Firmware updates (FR-20) with the real device: the firmware does not know `ota_start` yet, and there is no firmware release. Until then only the tests show the screen with a new version
- Control without internet (part 6)
- The page Tanya with real keys and on Vercel: only tested with fake providers so far. AC buttons in a chat are a later stage.
