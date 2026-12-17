# CLAUDE.md

Standing rules for AI coding agents that work in this repository.

## Project

AURA (Ambient Usage & Room Assistant) is an IoT device that monitors a room with an mmWave radar (presence, no camera) and controls an air conditioner (AC) through IR (infrared), from a phone over the internet and over local WiFi. It is the first project of BIPANG Project Collab. This monorepo holds `firmware/` (microcontroller code), `dashboard/` (app/web to monitor and control), `hardware/` (schematic, PCB, BOM, enclosure), `docs/` (specs, design notes, guides, QC results), and `media/` (photos, logos, thumbnails, video assets).

## Rules

- **Language:** Everything written to the repo is in English: docs, comments, commit message suggestions, and issue/PR text.
- **Git:** Do not commit, push, create branches, or rewrite history. The repo owner commits manually. You may run read-only git commands.
- **Secrets:** This repo is public. Never commit or write WiFi passwords, MQTT credentials, tokens, API keys, `.env` files, or `secrets.h`. Only example files with fake values are allowed (`*.example`, such as `.env.example`, and `secrets.example.h`). See [SECURITY.md](SECURITY.md).
- **Safety:** Anything that involves 220V mains must be flagged for QC (quality control) review by Raden. Do not design it on your own. Version 1 runs on 5V and controls the AC only through IR.
- **Scope:** Do only what the prompt asks. Do not invent requirements, pick a tech stack, or scaffold code unless you are explicitly asked.
- **Licenses:** Code is MIT, `hardware/` is CERN-OHL-P-2.0, `docs/` and `media/` are CC BY 4.0. Never edit license files.
- **Report:** Every task must end with a report in the format below.

## Report format

When finished, output the report below as your **final message**, inside a single fenced code block with language `markdown`, so it can be copied in one go. Do not save the report as a file in the repo.

```markdown
# Agent Report: <task name>

## Summary
<2 to 4 sentences: what was done, and whether everything in the prompt was completed.>

## Files changed
| File | Change (added / modified / renamed from X / deleted) | Short description |
|---|---|---|

## Files intentionally not changed
| File | Reason |
|---|---|

## Decisions and terminology
<Bullet list of translation or design choices a reviewer should know about, e.g. how a term was translated, anything reworded beyond a literal translation.>

## Verification
| Check | Command | Result |
|---|---|---|

## Other findings
<Anything a reviewer should know that does not fit above, with file:line where useful. "None" if none.>

## Open questions / risks
<Anything ambiguous, skipped, or that needs a human decision. "None" if none.>

## Deviations from the prompt
<Anything done differently from the instructions, and why. "None" if none.>

## Suggested commit message
<Conventional Commits format, English, e.g. "docs: translate repository docs to English and add CLAUDE.md">
```
