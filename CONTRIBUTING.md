# How to Contribute to AURA

This guide is for all team members, including people who have never used Git. No need to rush. Follow the steps one at a time.

## Main rules (required)

1. **Do not push directly to `main`.** `main` is locked. All changes go through a Pull Request (PR).
2. **Mufid or Raden must review** every PR before it is merged. One approval from either of them is enough.
3. **Do not commit secrets**: WiFi passwords, tokens, API keys, MQTT passwords, and so on. This repo is public. See [SECURITY.md](SECURITY.md) for details.
4. **One PR = one topic.** Do not mix firmware, PCB, and video changes in one PR.

## Who is responsible for what

| Folder | Maintainer | Content |
|---|---|---|
| `firmware/` | Mufid | ESP32 code |
| `dashboard/` | Mufid | Web/app to control from a phone |
| `hardware/` | Faiz, Rajib | Schematic, PCB, BOM, enclosure |
| `docs/` | Everyone, QC by Raden | Specs, guides, QC reports |
| `media/` | Sultan | Logos, photos, thumbnails |

This table shows who works on each folder. Maintainers are responsible for the work in their folder, but they do not review PRs. All PRs, for all folders, are reviewed by Mufid (`@MufidJK`) or Raden. One approval from either of them is enough.

## Workflow (step by step)

### 0. Set up once

```bash
git config --global user.name "Your Name"
git config --global user.email "your-github-email@example.com"
git clone https://github.com/MufidJK/aura.git
cd aura
```

Not used to the terminal yet? Use [GitHub Desktop](https://desktop.github.com/). The steps are the same, but you use buttons.

### 1. Get the latest version first

```bash
git checkout main
git pull
```

### 2. Create a new branch

Branch name format: `type/short-description`

| Type | Used for | Example |
|---|---|---|
| `feat/` | New feature | `feat/read-mmwave-sensor` |
| `fix/` | Bug fix | `fix/ir-ac-not-turning-on` |
| `hw/` | Hardware change | `hw/pcb-v1` |
| `docs/` | Documentation | `docs/installation-guide` |
| `media/` | Media assets | `media/bipang-logo` |
| `chore/` | Cleanup, config | `chore/update-gitignore` |

```bash
git checkout -b feat/read-mmwave-sensor
```

### 3. Do your work, then commit

First, check what has changed. **Make sure there are no secret files**:

```bash
git status
git diff
```

Then commit with a clear message. We use the [Conventional Commits](https://www.conventionalcommits.org/) format:

```
type(area): short summary
```

Examples:

```
feat(firmware): read presence data from LD2410C
fix(dashboard): AC button does not respond on phone
docs(hardware): add BOM version 1
```

```bash
git add name-of-the-changed-file
git commit -m "feat(firmware): read presence data from LD2410C"
```

Avoid `git add .` if you are not sure what is in there. This way, secret files are not added by accident.

### 4. Push and open a Pull Request

```bash
git push -u origin feat/read-mmwave-sensor
```

Open GitHub, click **Compare & pull request**, fill in the template, then ask Mufid or Raden for a review.

### 5. Review and merge

- The reviewer leaves comments or approves.
- If changes are needed, commit again on the same branch. The PR updates automatically.
- After it is approved, merge with **Squash and merge**, then delete the branch.

## Issues

Do you want to report a bug, suggest a feature, or create a task? Open the **Issues** tab and choose the matching template. If your work comes from an issue, write `Closes #number` in the PR. The issue then closes automatically.

## Large files

Git is not good with large files. Put raw videos and high-resolution photos in the team Google Drive. In the repo, add only the link or a small version.
