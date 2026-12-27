# AURA

**Ambient Usage & Room Assistant**

An IoT device for **monitoring a room with an mmWave radar** and **controlling an air conditioner (AC) through IR (infrared)**. You can monitor and control it from your phone, over the internet or over local WiFi.

A project by **BIPANG Project Collab**.

![status](https://img.shields.io/badge/status-early%20stage-orange)
![license code](https://img.shields.io/badge/code-MIT-blue)
![license hardware](https://img.shields.io/badge/hardware-CERN--OHL--P--2.0-green)
![license docs](https://img.shields.io/badge/docs%20%26%20media-CC%20BY%204.0-lightgrey)

## Why the name AURA?

**AURA = Ambient Usage & Room Assistant**

- **Ambient**: the device quietly "feels" the mood of the room through sensors, without being told to first. This idea is called *ambient intelligence*, the direction of today's smart homes.
- **Usage**: it understands how the room is used, for example when someone is there, when the room is empty, and when the person in it is probably asleep.
- **Room Assistant**: it is not just a sensor. It is an assistant that helps keep the room comfortable, for example by controlling the AC.

The word "aura" means the atmosphere you can feel from a place. It fits, because AURA "senses" the room **without a camera**, using only radar signals.

## BIPANG Project Collab

**BIPANG = Building Innovative Projects And Next-gen Gadgets**

BIPANG is the name of our collaboration team. We are 5 people with different backgrounds (software, electronics, QC (quality control), documentation). Together we build devices that are fit for real use and meet industry standards. **AURA** is BIPANG's first project.

## What is this project?

AURA is made so that a room can "understand" the people in it. The ideas:

- **Know if someone is in the room** with an mmWave radar sensor. It does not use a camera, so privacy stays safe.
- **Control the AC automatically** with IR signals, like a normal remote. For example, the AC turns off by itself when the room is empty.
- **Control it from your phone**, over the internet or over home WiFi.
- **It keeps working when the internet is down.** Basic automation runs on the device itself.

Goal for the first version: a prototype that is neat, safe, and easy to understand for people without a technical background. It is not a certified product yet.

## Status

🚧 **Early stage.** The [firmware](firmware/README.md) and the [dashboard](dashboard/README.md) exist and are being tested. There is no final schematic yet.

Goal: the prototype is finished before **5 January 2027**.

## Team

| Name | Role |
|---|---|
| Mufid (Jeka) | Software: firmware, backend, dashboard, remote control |
| Faiz | Device design, PCB, wiring, assembly |
| Raden | QC (quality control), fitness-for-use audit, and safety |
| Rajib | Electrical work and technician |
| Sultan | Documentation and video (IG, TikTok, YouTube) |

Member profiles are in [docs/team/](docs/team/).

## Repository structure

```
.
├── firmware/    Code that runs on the microcontroller (ESP32)
├── dashboard/   App/web to monitor and control from a phone
├── ai/          Research on the room temperature forecast (Python)
├── hardware/    Schematic, PCB, BOM, enclosure design
├── docs/        Specs, design notes, user guides, QC results
├── media/       Photos, logos, thumbnails, video assets (small files only)
└── .github/     Issue/PR templates and review rules
```

Each folder has its own README that explains what is inside.

The [cooling forecast](ai/cooling/README.md) estimates how warm the room will be 30 minutes ahead while the AC is on; so far the dashboard shows it only with the simulated device, and it is not yet tested in a team member's room. The public datasets behind it are not in this repository.

## Want to help?

First, read [CONTRIBUTING.md](CONTRIBUTING.md). In short:

1. Never push directly to `main`. Create a branch, then open a Pull Request (PR).
2. Mufid or Raden must review it before it is merged. One approval from either of them is enough.
3. **Never commit a WiFi password, token, API key, or any other secret.** This repo is public, so everyone can see it. Read [SECURITY.md](SECURITY.md).

## License

The AURA repo uses different licenses for different types of content:

| Content | License | File |
|---|---|---|
| Code (`firmware/`, `dashboard/`, `ai/`, etc.) | MIT | [LICENSE](LICENSE) |
| Hardware design (`hardware/`) | CERN-OHL-P-2.0 | [hardware/LICENSE](hardware/LICENSE) |
| Documents and media (`docs/`, `media/`) | CC BY 4.0 | [docs/LICENSE](docs/LICENSE), [media/LICENSE](media/LICENSE) |

This means anyone may use, change, and share it again, as long as they give credit to the BIPANG Project Collab team.

## ⚠️ Electrical safety note

This device is designed to run on **5V (USB)**. The AC is controlled with IR signals. The device is not connected directly to 220V mains. If any part touches 220V, Raden (QC) must check it before anyone tries it.
