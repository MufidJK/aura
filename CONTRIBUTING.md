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
git config --global user.email "ID+username@users.noreply.github.com"
git clone https://github.com/MufidJK/aura.git
cd aura
```

This repo is public, so anyone can see the email in every commit. Find your own noreply address in GitHub **Settings > Emails** and use it in the command above. On the same page, turn on **Keep my email addresses private** and **Block command line pushes that expose my email**; commits made with the noreply address still count as your contributions.

Not used to the terminal yet? Use [GitHub Desktop](https://desktop.github.com/). The steps are the same, but you use buttons.

### 1. Get the latest version first

```bash
git checkout main
git pull
```

### 2. Create a new branch

Branch name format: `<first-name>/<short-task>`

Use your own first name, then a few words about the task. Write everything in lowercase and join words with hyphens. The type of change (`feat`, `fix`, `docs`, and so on) goes only in the commit message, not in the branch name.

| Who | Example |
|---|---|
| Mufid | `mufid/english-translation` |
| Faiz | `faiz/pcb-v1` |
| Raden | `raden/qc-checklist` |
| Sultan | `sultan/logo` |
| Rajib | `rajib/wiring-diagram` |

```bash
git checkout -b mufid/read-mmwave-sensor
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

Allowed types:

| Type | Meaning |
|---|---|
| `feat` | A new feature |
| `fix` | A bug fix |
| `docs` | Documentation only |
| `hw` | Hardware design files |
| `media` | Photos, logos, video assets |
| `test` | Adding or changing tests |
| `refactor` | Code cleanup that does not change behavior |
| `chore` | Maintenance and config |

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
git push -u origin mufid/read-mmwave-sensor
```

Open GitHub, click **Compare & pull request**, fill in the template, then ask Mufid or Raden for a review.

Wait for the `firmware` check to be green before asking for a review.

### 5. Review and merge

- The reviewer leaves comments or approves.
- If changes are needed, commit again on the same branch. The PR updates automatically.
- After it is approved, merge with **Create a merge commit**, then delete the branch. A merge commit keeps the branch history visible in the network graph.

## Issues

Do you want to report a bug, suggest a feature, or create a task? Open the **Issues** tab and choose the matching template. If your work comes from an issue, write `Closes #number` in the PR. The issue then closes automatically.

## Large files

Git is not good with large files. Put raw videos and high-resolution photos in the team Google Drive. In the repo, add only the link or a small version.
