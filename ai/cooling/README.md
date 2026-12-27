# Cooling forecast: data (stage 1)

The goal of the whole feature: while the AC is on, the dashboard says how warm the room
will be in 30 minutes and, when it is sure enough, how many minutes are left until the
target temperature. The model will be trained only on public datasets. Nobody records
any data.

This folder holds stage 1 only: it turns two public datasets into one clean table and one
list of "AC turned on" sessions. There is no model yet. The numbers are in
[DATA_REPORT.md](DATA_REPORT.md).

## Datasets

| Dataset | Licence | Use |
|---|---|---|
| [Hanoi, 49 apartments, every 15 min](https://data.mendeley.com/datasets/s9wkdww94w/2) | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) | training and tests by apartment |
| [RESIDE-AC, Hyderabad, 11 bedrooms, every 5 min](https://figshare.com/articles/dataset/16869439) | [CC0](https://creativecommons.org/publicdomain/zero/1.0/) | training and tests by home |
| [Philippines, split air conditioners](https://data.mendeley.com/datasets/whc6r8w86g/1) | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) | **locked** final exam |

The Philippine file stays unopened until a later stage, after the model is chosen. The
program only checks that it exists and records its SHA-256.

No data file belongs in this repository: no raw file, no cleaned table, no sample rows.

## Run it

You need Python 3.11 or newer and git. Run everything from the repository root.

1. Download the archives into one folder outside the repository. Keep their names.
   - Hanoi: use a browser, the site does not give the file to scripts.
   - Hyderabad: <https://ndownloader.figshare.com/files/38686209>. It arrives as
     `dataset.zip`; `reside.zip` is also accepted.
   - Philippines: `filipina-ac.zip`.
2. Install, in PowerShell:

   ```powershell
   py -m venv .venv
   .\.venv\Scripts\Activate.ps1
   pip install -r ai/cooling/requirements.txt
   $env:PYTHONPATH = "ai/cooling/src"
   ```

   In Git Bash:

   ```bash
   py -m venv .venv
   source .venv/Scripts/activate
   pip install -r ai/cooling/requirements.txt
   export PYTHONPATH=ai/cooling/src
   ```

3. Rebuild everything:

   ```bash
   python -m cooling.prepare --data <folder with the archives> --out ai/cooling/out
   ```

`--out` must be outside the repository or in a folder that git ignores; other places
inside the repository are refused. The command writes `table.csv.gz` and `sessions.csv`
there, and rewrites `ai/cooling/DATA_REPORT.md`.

## Tests

```bash
pytest ai/cooling
```

The tests use small made-up tables and do not need the datasets. One test is marked
`realdata` and is skipped unless `AURA_AI_DATA` points to the folder with the archives.

## Output

`table.csv.gz`: one row per room and time step.

| Column | Meaning |
|---|---|
| `dataset`, `home`, `room`, `room_type` | `home` is the unit for every later train and test split |
| `time`, `step_min` | local time as published, and the native step |
| `temp_c`, `humidity_pct` | empty when missing or impossible |
| `ac_on` | 1 on, 0 off, empty when unknown |
| `temp_filled`, `humidity_filled` | true where a short gap was filled with a straight line |

`sessions.csv`: one row per session.

| Column | Meaning |
|---|---|
| `session_id`, `dataset`, `home`, `room` | the id is the room and the start time |
| `start`, `temp_start` | first reading with the AC on, and its temperature |
| `minutes_on` | from the first to the last reading with the AC on, at most 120 |
| `drop_15`, `drop_30`, `drop_60` | start temperature minus the temperature that many minutes later; empty when the session is shorter |
| `does_not_cool` | no reading in the session is below `temp_start` |

The AC status in both datasets is a derived label, not a remote-control log. Read
section 6 of the [data report](DATA_REPORT.md) before using it.

## Credits

- Wang, Yuanchen; Schwede, Dirk; Pham, Thi Hai Ha; Hoa, Nguyen Thi; Binh, Pham Tien;
  Thang, Nguyen Cong; Stergiaropoulos, Konstantinos (2024). *15-minute measurement datasets from 49 residential
  apartments in hot and humid climates for hygrothermal building simulation and occupant
  behavior studies*. Mendeley Data, v2. <https://doi.org/10.17632/s9wkdww94w.2>. CC BY 4.0.
- Tejaswini, D., Ramapragada, P., Gundepudi, S., Kandukuri, P. R., Garg, V., Mathur, J.
  and Gupta, R. *RESIDE-AC: residential electricity current and appliance dataset for
  AC-event detection from Indian dwellings*. figshare.
  <https://doi.org/10.6084/m9.figshare.16869439>. CC0.
- Brucal, S. G. (2024). *Modeling steady state power consumption in split air condition
  units based on indoor environmental condition using cumulative sum and machine learning
  techniques*. Mendeley Data. <https://doi.org/10.17632/whc6r8w86g.1>. CC BY 4.0.

The datasets were cleaned and cut into sessions; the changes are listed in
[DATA_REPORT.md](DATA_REPORT.md). The authors do not endorse this project.
