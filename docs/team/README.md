# docs/team/

This folder holds one profile for each member of BIPANG Project Collab. It has two goals. First, every member makes a real first commit, so their GitHub account shows up in the repository's contributors list. Second, members who are new to GitHub practice the full flow once: create a branch, add a file, open a Pull Request (PR), get a review, and merge.

## Members

| Name | Role | Profile |
|---|---|---|
| Mufid (Jeka) | Software: firmware, backend, dashboard, remote control. Repo owner and reviewer. | [mufid.md](mufid.md) |
| Faiz | Device design, PCB, wiring, assembly | [faiz.md](faiz.md) |
| Raden | QC (quality control), fitness-for-use audit, electrical safety. Reviewer. | [raden.md](raden.md) |
| Rajib | Electrical work and technician | [rajib.md](rajib.md) |
| Sultan | Documentation, photos and videos (IG, TikTok, YouTube) | [sultan.md](sultan.md) |

Each profile link works once that member's PR is merged.

## Privacy rules

This repo is **public**, so everyone on the internet can read your profile.

- Do **not** write phone numbers, email addresses, home addresses, student ID numbers, or birth dates.
- Do **not** add photos of other people.
- Your full name is optional. A first name is enough.

## Option A: use only the GitHub website (recommended for beginners)

1. Before you start, open GitHub **Settings > Emails** and turn on **Keep my email addresses private**.
2. Accept the collaborator invite. Check your email or [github.com/notifications](https://github.com/notifications).
3. Open [docs/team/TEMPLATE.md](TEMPLATE.md) on GitHub and copy its content. Use the **Copy raw file** button at the top right of the file, so you also get the hidden comment and the formatting.
4. Go to the `docs/team/` folder, then click **Add file > Create new file**.
5. Name the file `<your-first-name>.md` in lowercase (for example `faiz.md`), paste the template, and fill it in.
6. Click **Commit changes...**, choose **Create a new branch for this commit and start a pull request**, name the branch `<your-first-name>/team-profile` (for example `faiz/team-profile`), then click **Propose changes**.
7. Fill in the PR template, then click **Create pull request**.
8. Wait for Mufid or Raden to review. If they ask for changes, edit the file on the same branch. After approval, the PR is merged.

## Option B: use Git on your laptop

The flow is the same, with commands. If you have not cloned the repo yet, do step 0 in [CONTRIBUTING.md](../../CONTRIBUTING.md) first. In the commands below, replace `<name>` with your first name in lowercase.

1. Get the latest version and create your branch:

   ```bash
   git checkout main
   git pull
   git checkout -b <name>/team-profile
   ```

2. Create `docs/team/<name>.md`, copy the content of [TEMPLATE.md](TEMPLATE.md) into it, and fill it in.
3. Commit and push:

   ```bash
   git add docs/team/<name>.md
   git commit -m "docs(team): add <name> profile"
   git push -u origin <name>/team-profile
   ```

4. Open the PR on GitHub, fill in the PR template, and wait for a review from Mufid or Raden.

**Keep your email private:** before your first commit, set up your GitHub noreply address as described in step 0 of [CONTRIBUTING.md](../../CONTRIBUTING.md). Option A (website) needs no setup on your laptop.

## More rules

The general rules for branches, commits, and reviews are in [CONTRIBUTING.md](../../CONTRIBUTING.md).
