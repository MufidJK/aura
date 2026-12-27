# Firmware update over the internet (OTA)

| | |
|---|---|
| Status | **Agreed, 27 December 2026**; questions 7 and 8 of section 9 are open. Nothing runs on a device yet |
| Covers | PRD FR-20 and SR-11, and open decision 6 of [ARCHITECTURE.md](ARCHITECTURE.md) section 12 |
| Written for | Mufid, Raden, Faiz |

## 1. Goal

Install new firmware on an AURA device without a USB cable, also when the person who wrote the firmware is in another city. A failed update must leave a device that still works.

**Not the goal:** installing every commit by itself. A person of the team starts every update.

One last upload with USB is needed first, because the firmware on the device today cannot receive an update.

## 2. Which way

| | How | For | Against |
|---|---|---|---|
| A | A laptop sends the firmware over the home WiFi (ArduinoOTA) | Small, has a password built in | Only works in the same house as the device, with a laptop that can build the firmware |
| **B (chosen)** | The device downloads a signed file from GitHub Releases | Works from any city. Free. The phone app is released there already | More parts: signing, and secrets must leave the firmware file |
| C | The firmware goes through the MQTT broker in small pieces | No second server | Uses the monthly traffic of the free plan, and the most code of our own |

**B** is the only one that fits: the software and the device are more than 100 km apart.

## 3. What happens during an update

1. The team publishes a firmware release on GitHub. GitHub builds the file and signs it.
2. In the app, a member opens Settings, sees the new version, and types the update password.
3. The device checks the rules of section 5. If one fails, it refuses and gives the reason.
4. It downloads the file into the **second** firmware slot. The running firmware stays as it is, and the buttons, the screen, and the automation keep working.
5. It checks the signature. If it is wrong, the file is never started.
6. It restarts into the new firmware, which is on trial for 5 minutes (section 6).
7. The app shows the new version, or that the device went back to the old one.

## 4. Security

| Risk | Protection |
|---|---|
| Somebody else offers a firmware file | Every file is signed. The device holds only the public key and refuses any other file |
| Somebody starts an update | Broker login **and** the update password (SR-11) |
| The password is read on the way | It is never sent. All members can read the messages of the device, so the app sends a proof instead: HMAC-SHA256 of the device ID, the version, and the command ID, with the password as the key |
| An old command is sent again | Only a version higher than the running one is accepted, and also higher than the last version that failed its trial. The device does not remember command IDs, so a command with a right proof that did not change the firmware can be sent again later by another member with a broker login: it was refused (for example AC on, IR busy, or an update running), the download failed, or the trial ended only because there was no connection or no power. The harm is small: it can only install a signed release that is newer than the running one |
| The command points to another server | The command has only a version number. The address is fixed in the firmware |
| The download is changed on the way | HTTPS with certificate check, and the signature |
| A secret is inside the public file | The release build has no `secrets.h` (next paragraph) |

**Secrets leave the firmware file.** Today the MQTT login is built into the firmware, so a public file would give it away. Proposed: firmware uploaded with USB still has `secrets.h` and copies the MQTT login and the update password into flash (NVS) once. Released firmware is built by GitHub without `secrets.h` and reads them from there. SR-09 in the PRD must then name NVS too. An update does not touch NVS, so the WiFi login, the learned AC codes, and the AC sessions stay too.

The private signing key is kept as a GitHub secret, with one backup outside GitHub. If it is lost, the next update needs USB again. **The update password** belongs to the device and is not the password of an app account. Mufid makes it once with a password manager: random, at least 20 characters, because every member can see the proof and could try to guess a short one. Mufid and Raden keep it in their password managers. It goes into `secrets.h` for the last USB upload and never into the repository or a group chat. The app asks for it at every update and does not store it. If it is lost or somebody else learns it, a new one is set with a USB upload.

## 5. When the device refuses

| Rule | Why |
|---|---|
| The AC is known to be on | After the restart, AURA no longer knows the state of the AC, and the running AC session is lost |
| An IR code is being learned or sent | Writing to flash can disturb the timing of the signal |
| An update is already running, or the last one is still on trial | One at a time |
| The version is not higher than the running one, or not higher than the last one that failed its trial | Section 4. A repaired firmware always gets a new number |
| The proof is wrong | After 5 wrong ones, nothing is accepted for 15 minutes |

During the download:

- The AC-off button always works (SR-05). The download waits while the IR code is sent.
- The download runs in its own task, so `loop()` does not wait for it (NFR-03).
- An interrupted download is thrown away. The old firmware just continues.

After the restart, the existing rules hold without a change: GPIO5 is LOW first (SR-07), no AC command is sent (SR-04), the 3-minute compressor rest starts again (SR-01), and the automation waits 2 minutes.

## 6. Going back by itself

The new firmware must do all of this within **5 minutes**, or the device restarts into the old one:

- `loop()` runs without a restart;
- no sensor is in error that worked before the update;
- WiFi and MQTT connect at least once.

The connection is part of the test on purpose: firmware that cannot connect could never be repaired from far away. If the internet is down for all of those 5 minutes, the device also goes back. That does no harm, and the same version can be tried again, because only a version that crashed or broke a sensor is remembered as failed. A power cut during the trial also brings back the old firmware.

After going back, the device takes a repaired firmware over the internet as usual, without USB. The repaired one gets a higher number: when 0.3.0 failed, 0.3.1 can be installed.

The trial cannot find everything. A mistake in the AC logic can pass it, so the unit tests and the review of every pull request (Mufid or Raden) come **before** a release.

## 7. What is already there

Checked in the pinned toolchain and in a build of 27 December 2026:

- The flash has two firmware slots of 6.25 MB. The firmware is 1.5 MB, so the flash layout does not change.
- The bootloader can go back to the old slot. By default the Arduino core accepts new firmware at once, so the trial needs `verifyRollbackLater()`.
- The `Update` library checks signatures, and the core has a tool to sign files (`bin_signing.py`). The check is only there when the firmware is built with the flag `UPDATE_SIGN`, which step 4 must add.
- GitHub sends the download on to a second server with another certificate authority, so the device needs the certificate bundle of ESP-IDF, not one fixed certificate.

Not checked yet: memory use with two encrypted connections at the same time, the time of a download, and how flash writes affect the radar and the IR signal.

## 8. Order of work

| Step | What | Needs the device |
|---|---|---|
| 1 | Rules, proof, version check, and trial as plain C++ with unit tests. **Written** in `firmware/lib/aura_ota/`, not connected in `main.cpp` | No |
| 2 | MQTT messages in SCHEMA.md, the update screen in the app, and the simulated device. **Written** | No |
| 3 | GitHub workflow that builds and signs a firmware release, and the Android workflow skips these releases. **Written** in `.github/workflows/firmware-release.yml`, not run on a real release yet. The signing key is not made yet ([firmware/README.md](../../firmware/README.md), section "Firmware releases") | No |
| 4 | Connect it in `main.cpp`, together with the AC sessions, after the OLED branch is merged. No firmware release is published before this step is done, because a released firmware cannot reach the broker yet | Yes: the last USB upload |
| 5 | Tests on the real device, with a USB cable ready | Yes |

Tests of step 5, all with somebody next to the device: a normal update; a file with a wrong signature; a wrong password; power off during the download; power off during the trial; firmware that cannot connect; a repaired version after a failed one; the AC-off button during a download.

## 9. Decisions

| # | Question | Answer | Who |
|---|---|---|---|
| 1 | Way A, B, or C? | **Decided (27 Dec 2026): B** | Mufid |
| 2 | Refuse while the AC is on? | **Decided (27 Dec 2026):** yes | Raden |
| 3 | Is 5 minutes, with these three checks, right for the trial? | **Decided (27 Dec 2026):** yes, as long as a repaired firmware can be installed afterwards (section 6) | Raden |
| 4 | Does a password that is proven, not sent, meet SR-11? | **Decided (27 Dec 2026):** yes | Raden |
| 5 | Who may know the update password? | **Decided (27 Dec 2026):** Mufid and Raden | Mufid |
| 6 | Must Raden approve each firmware release before it is published? | **Decided (27 Dec 2026):** no, so that nobody has to wait. Any member may approve a release, and Mufid must know about it | Raden |
| 7 | What happens when somebody turns the AC on during the download? | **Open.** Proposal: the download continues, and the restart waits until the AC is off | Raden |
| 8 | When the trial fails while the AC is on, the device restarts into the old firmware anyway, and AURA no longer knows the state of the AC. Is that acceptable? | **Open** | Raden |
