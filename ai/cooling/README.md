# Cooling forecast: data and simple guesses (stages 1 to 3)

The goal of the whole feature: while the AC is on, the dashboard says how warm the room
will be in 30 minutes and, when it is sure enough, how many minutes are left until the
target temperature. The model will be trained only on public datasets. Nobody records
any data.

So far this folder:

1. turns two public datasets into one clean table and one list of "AC turned on" sessions
   ([DATA_REPORT.md](DATA_REPORT.md));
2. builds the inputs a model may see at any moment of a session;
3. measures how good simple guesses are ([BASELINE_REPORT.md](BASELINE_REPORT.md)).

There is no model yet.

## Datasets

| Dataset | Licence | Use |
|---|---|---|
| [Hanoi, 49 apartments, every 15 min](https://data.mendeley.com/datasets/s9wkdww94w/2) | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) | training, and test A by apartment |
| [RESIDE-AC, Hyderabad, 11 bedrooms, every 5 min](https://figshare.com/articles/dataset/16869439) | public download, no licence stated | **testing only** (test B) |
| [Philippines, split air conditioners in classrooms and offices](https://data.mendeley.com/datasets/whc6r8w86g/1) | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) | **locked** final exam |

**Hyderabad** has an empty licence field on figshare. It is used only for testing: nothing
that ships in the dashboard is learned from it, and none of its data is republished.

**Philippines.** This code does not extract, list or read the file. It only checks that it
exists and records its SHA-256. Its rooms are classrooms and offices, not bedrooms. It is
not a completely unseen exam: before this work, the column names and value ranges of 3 rooms
were read to check the zip, and an early trial, separate from this code, trained and tested
other models on this dataset (random forest at +30 minutes: 1.08 °C, average curve:
1.31 °C). It is still a useful final exam, because no choice in this code is made with it.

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

3. Rebuild everything, in this order:

   ```bash
   python -m cooling.prepare --data <folder with the archives> --out ai/cooling/out
   python -m cooling.examples --out ai/cooling/out
   python -m cooling.baselines --out ai/cooling/out
   ```

`--out` must be outside the repository or in a folder that git ignores; other places
inside the repository are refused. Besides the data files there, `prepare` rewrites
`ai/cooling/DATA_REPORT.md` and `baselines` rewrites `ai/cooling/BASELINE_REPORT.md`.

## Tests

```bash
pytest ai/cooling
```

The tests use small made-up tables and do not need the datasets. Tests marked `realdata`
are skipped unless `AURA_AI_DATA` points to the folder with the archives. One of them takes
200 random examples of each dataset, changes every raw value after "now", cleans and
searches the sessions again, and expects the same inputs.

## Output

`table.csv.gz`: one row per room and time step.

| Column | Meaning |
|---|---|
| `dataset`, `home`, `room`, `room_type` | `home` is the unit for every train and test split |
| `time`, `step_min` | local time as published, and the native step |
| `temp_c`, `humidity_pct` | empty when missing or impossible |
| `ac_on` | 1 on, 0 off, empty when unknown |
| `temp_filled`, `humidity_filled` | true where a short gap was filled with a straight line |

`sessions.csv`: one row per session.

| Column | Meaning |
|---|---|
| `session_id`, `dataset`, `home`, `room` | the id is the room and the start time |
| `start`, `temp_start` | first reading with the AC on, and its temperature |
| `on_time` | when the AC turned on: Hyderabad, the exact minute in the 1-minute AC record; Hanoi, `start` (the true time can be up to 15 minutes earlier) |
| `temp_before` | last measured temperature before `on_time`, at most 15 minutes old |
| `minutes_on` | from the first to the last reading with the AC on, at most 120 |
| `drop_15`, `drop_30`, `drop_60` | `temp_start` minus the temperature that many minutes later; empty when the session is shorter |
| `does_not_cool` | no reading in the session is below `temp_start` |

The AC status in both datasets is a derived label, not a remote-control log. Read
section 6 of the [data report](DATA_REPORT.md) before using it.

`examples.csv.gz`: one row per moment ("now") inside a session, that is a measured reading
while the AC is on, 0 to 60 minutes after `on_time`. `groups.csv` holds the 5 groups of
homes of test A; they are also listed in the baseline report.

## What a model may see

| Input | Meaning at "now" |
|---|---|
| `temp_now`, `humidity_now` | the last measured values |
| `minutes_since_on` | minutes since `on_time` |
| `temp_before`, `change_since_before` | temperature before the AC turned on, and the change since |
| `change_last_15` | change over the last 15 minutes |
| `earlier_count` | earlier sessions of the same room that ended before this one started, at most 3 |
| `earlier_drop_15`, `earlier_drop_30`, `earlier_drop_60` | their average `temp_before` minus the temperature 15, 30 and 60 minutes after `on_time` |

- Filled values are never used: a straight line across a gap uses the reading after it. The
  last measured reading is used instead. If it is more than 15 minutes older than the time
  asked for, there is no example.
- A value that does not exist, such as a drop without an earlier session, is left empty,
  never 0.
- No input names the dataset, home or room. Nothing known only later is an input: the
  length or end of the session, or whether it cooled.

The other columns are not inputs: `dataset`, `home`, `room`, `session_id` and `time` say
where the example is from; `room_ahead_15`, `_30`, `_60` are the guess "this room before"
(it uses past sessions only); `ahead_15`, `_30`, `_60` are the answers.

### The same inputs from AURA

AURA sends `temp_c` and `humidity_pct` every 15 seconds and knows when the AC was turned
on: by the app, the button, the automation, or the original remote when the IR receiver
sees it. `temp_now` and `humidity_now` are the latest message, `minutes_since_on` is the
time since that turn-on, `temp_before` is the last `temp_c` before it, `change_last_15` is
`temp_now` minus the `temp_c` of 15 minutes ago, and each earlier session gives its drops
from the `temp_c` values 15, 30 and 60 minutes after its turn-on. **Not possible with what
AURA keeps today:** no telemetry history is stored (FR-17 is still open and `telemetry` is
not retained), so `change_last_15` and the `earlier_*` inputs need something that keeps the
last 15 minutes and a short record of the last 3 sessions. `temp_before` and the turn-on
time must be kept from the moment of the command; `state` is sent again at every reconnect,
so its `ts` is not always the turn-on time. IR is one-way: without the outlet probe AURA
cannot know that the AC really turned on or stayed on.

## Simple guesses and the pass rule

Four guesses: **no change**; **same speed** (the last 15 minutes go on); **average curve**
(other homes at the same minute since the start); **this room before** (the last 3 sessions
of the same room, or the average curve without them).

- **Test A, Hanoi:** 5 groups of homes, fixed seed. Every home is tested once by something
  that never saw it.
- **Test B, new country:** everything learned from Hanoi only, tested on the 11 Hyderabad
  homes. "This room before" may use earlier sessions of the same Hyderabad room.
- **Error:** average absolute error in °C, per home first, then over homes.
- **Main number:** +30 minutes, 10 to 24 minutes after the start.

**Pass rule for stage 4, fixed before the model is built:** on the main number, the model
must have an average error at least 10 % lower than the best simple guess, and be better
than it in more than half of the homes, in test A **and** in test B.

Stage 4 will test a model that starts from the general pattern of the Hanoi homes and
corrects itself after every AC session of the room (Bayesian updating). A more complex
model is used only if it passes the same rule.

## Limits

- The numbers can look better than real use. The AC labels in both datasets were made with
  help from room temperature, so the start was chosen by people or programs that knew what
  the temperature did next. This is why the main number is not measured at the start.
- The model cannot tell whether an AC is broken.
- The dashboard will show nothing in the first 10 minutes.
- Only sessions with at least 30 minutes of AC on are examples.

## Credits

- Wang, Yuanchen; Schwede, Dirk; Pham, Thi Hai Ha; Hoa, Nguyen Thi; Binh, Pham Tien;
  Thang, Nguyen Cong; Stergiaropoulos, Konstantinos (2024). *15-minute measurement datasets from 49 residential
  apartments in hot and humid climates for hygrothermal building simulation and occupant
  behavior studies*. Mendeley Data, v2. <https://doi.org/10.17632/s9wkdww94w.2>. CC BY 4.0.
- Tejaswini, D., Ramapragada, P., Gundepudi, S., Kandukuri, P. R., Garg, V., Mathur, J.
  and Gupta, R. *RESIDE-AC: residential electricity current and appliance dataset for
  AC-event detection from Indian dwellings*. figshare.
  <https://doi.org/10.6084/m9.figshare.16869439>. Public download, no licence stated.
- Brucal, S. G. (2024). *Modeling steady state power consumption in split air condition
  units based on indoor environmental condition using cumulative sum and machine learning
  techniques*. Mendeley Data. <https://doi.org/10.17632/whc6r8w86g.1>. CC BY 4.0.

The datasets were cleaned and cut into sessions; the changes are listed in
[DATA_REPORT.md](DATA_REPORT.md). The authors do not endorse this project.
