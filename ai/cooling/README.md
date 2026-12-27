# Cooling forecast: data, models, and the version we ship

The goal of the whole feature: while the AC is on, the dashboard says how warm the room
will be in 30 minutes and, when it is sure enough, how many minutes are left until the
target temperature. Everything is learned from public datasets: nobody records data for
training. One real bedroom can be recorded to [test](#test-in-one-room) the frozen forecast.
The research is finished: see [What we ship](#what-we-ship). It gives the temperature, and
it is never sure enough to give the minutes.

This folder:

1. turns two public datasets into one clean table and one list of "AC turned on" sessions
   ([DATA_REPORT.md](DATA_REPORT.md));
2. builds the inputs a model may see at any moment of a session;
3. measures how good simple guesses are ([BASELINE_REPORT.md](BASELINE_REPORT.md));
4. trains three small models, chooses one by a fixed rule and tests whether it beats the
   best simple guess ([MODEL_REPORT.md](MODEL_REPORT.md));
5. freezes the version that ships in [forecast.json](forecast.json) and decides by a fixed
   rule when it may say "minutes left";
6. runs the final exam once, on data that was kept aside
   ([EXAM_PLAN.md](EXAM_PLAN.md), [EXAM_REPORT.md](EXAM_REPORT.md));
7. scores the frozen forecast on the recording of one real room, by rules written before
   any such data ([ROOM_TEST_PLAN.md](ROOM_TEST_PLAN.md)).

The dashboard shows the result on its Kamar page. So far only the simulated device sends
what it needs.

## Datasets

| Dataset | Licence | Use |
|---|---|---|
| [Hanoi, 49 apartments, every 15 min](https://data.mendeley.com/datasets/s9wkdww94w/2) | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) | training, and test A by apartment |
| [RESIDE-AC, Hyderabad, 11 bedrooms, every 5 min](https://figshare.com/articles/dataset/16869439) | public download, no licence stated | **testing only** (test B) |
| [Philippines, split air conditioners in classrooms and offices](https://data.mendeley.com/datasets/whc6r8w86g/1) | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) | final exam, after everything was frozen |

**Hyderabad** has an empty licence field on figshare. It is used only for testing: nothing
that ships in the dashboard is learned from it, and none of its data is republished.

**Philippines.** Stages 1 to 5 do not read the file; they only check that it exists and
record its SHA-256. Only the final exam reads it. Its rooms are classrooms and offices, not
bedrooms. It was not a completely unseen exam: before this work, the column names and value
ranges of 3 rooms were read to check the zip, and an early trial, separate from this code,
trained and tested other models on this dataset (random forest at +30 minutes: 1.08 °C,
average curve: 1.31 °C). It is still a useful final exam, because no choice in this code is
made with it.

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
   pip install -r ai/cooling/requirements.txt -r ai/cooling/requirements-charts.txt
   $env:PYTHONPATH = "ai/cooling/src"
   ```

   In Git Bash:

   ```bash
   py -m venv .venv
   source .venv/Scripts/activate
   pip install -r ai/cooling/requirements.txt -r ai/cooling/requirements-charts.txt
   export PYTHONPATH=ai/cooling/src
   ```

3. Rebuild everything, in this order:

   ```bash
   python -m cooling.prepare --data <folder with the archives> --out ai/cooling/out
   python -m cooling.examples --out ai/cooling/out
   python -m cooling.baselines --out ai/cooling/out
   python -m cooling.train --out ai/cooling/out
   ```

   The last step takes a few minutes. The charts need `requirements-charts.txt`; without
   it the report is written without them.

4. Freeze the version that ships, then, after `EXAM_PLAN.md` exists, run the exam:

   ```bash
   python -m cooling.freeze --out ai/cooling/out
   python -m cooling.exam --data <folder with the archives> --out ai/cooling/out
   ```

   The exam was run once. Running it again repeats it; it does not make a new exam.

`--out` must be outside the repository or in a folder that git ignores; other places
inside the repository are refused. Besides the data files there, `prepare` rewrites
`ai/cooling/DATA_REPORT.md`, `baselines` rewrites `ai/cooling/BASELINE_REPORT.md`,
`train` rewrites `CHOICE.json`, `MODEL_REPORT.md` and `charts/` in `ai/cooling`, `freeze`
rewrites `forecast.json` and `forecast_cases.json`, and `exam` rewrites `EXAM_REPORT.md`.

## Tests

```bash
pytest ai/cooling
```

The tests use small made-up tables and do not need the datasets. Tests marked `realdata`
are skipped unless `AURA_AI_DATA` points to the folder with the archives. Two of them take
200 random examples of each dataset, change every raw value after "now", clean and search
the sessions again, and expect the same inputs, and the same prediction from all three
models. Another does the same with the complete shipped forecast. The exam is tested from
start to end on made-up workbooks, and `test_frozen.py` checks every case of
`forecast_cases.json`.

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

`model/weights_*.json`: the trained weights and range widths, one file for each model and
for "this room before". They are not in the repository.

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

## The models

Three models predict the temperature change 15, 30 and 60 minutes ahead:

- **M1, adaptive curve:** the average curve of the Hanoi homes, moved towards this room
  after every AC session of the room (Bayesian updating).
- **M2, adaptive linear model:** a weighted sum of the inputs, then the same room
  correction on what it still gets wrong.
- **M3, boosted trees:** a few hundred small decision trees on the same inputs.

The choice is made on test A only, with settings chosen inside the training groups. It is
written to `CHOICE.json`; test B is refused without that file. A simpler model that is at
most 0.01 °C worse is preferred.

**What a model learns.** How a room usually cools in the minutes after the AC turns on, and
how far one room tends to be from that: M1 and M2 keep a correction for the room that grows
more certain with every session.

**What it does not know.** The set temperature, the fan speed, the weather outside, sun,
doors, people, the size of the room, or whether the AC really turned on. A room that warms
again while the AC is on is not predicted by anything here.

**Why the simple guess is strong.** "This room before" already uses the most useful fact:
the same room, with the same AC, usually cools the same way. What differs from one session
to the next comes mostly from things nobody measures, so a model has only a little left to
gain: M2 was 15 % better on Hanoi homes it had not seen, and 6 % better in Hyderabad.

## Result

**The chosen model, M2, did not pass.** On the main number:

| Test | M2 | This room before | M2 needs at most | M2 better in (needs) |
| --- | --- | --- | --- | --- |
| A, Hanoi homes never seen | 0.314 °C | 0.370 °C | 0.333 °C: met | 48 of 48 homes (25) |
| B, Hyderabad | 0.396 °C | 0.420 °C | 0.378 °C: **not met** | 8 of 11 homes (6) |

So the version to ship is **"this room before", with the average curve for a new room**.
The details are in [MODEL_REPORT.md](MODEL_REPORT.md). M1 did better than it in test B, but
choosing M1 for that would be choosing by the test.

## What we ship

**A forecast that learns an average curve from 48 homes and then learns from the room
itself.** The temperature 15, 30 and 60 minutes ahead is the average change of the last 3 AC
sessions of the room, from the same minute after the AC turned on. A room without them gets
the average curve of the 48 Hanoi homes. Each temperature comes with a range that aims to
hold the truth 8 times out of 10.

**Minutes left are never shown.** The rule was: show a time only if at least 75 % of the
shown times are right (within 10 minutes), decided on Hanoi. The best width reached 40 % for
a target 1 °C below and 62 % for 2 °C below, and that 62 % rests on 33 shown times in 3 homes. Hanoi
has a reading only every 15 minutes, which records the real moment late. That probably makes
the rule harder to pass there; it was not changed afterwards.

Error in °C at moments 10 to 24 minutes after the AC turned on:

|  | Test A: Hanoi homes never seen | Test B: Hyderabad | Final exam: Philippines |
| --- | --- | --- | --- |
| Homes (exam: rooms) | 48 | 11 | 4 |
| +15 min: this forecast / no change | 0.255 / 0.485 | 0.298 / 0.606 | 0.648 / 0.747 |
| **+30 min: this forecast / no change** | **0.370 / 0.744** | **0.420 / 0.912** | **0.909 / 0.984** |
| +60 min: this forecast / no change | 0.529 / 1.051 | 0.581 / 1.275 | 1.438 / 1.425 |
| Range holds the truth at +30 min (aim 80 %) | 80 % | 75 % | 58 % |
| Minutes left shown | never | never | never |

- **Expect test A only in rooms like those it learned from.** In a new country the range
  held about 75 % of the time instead of 80 % (test B), and in the exam's classrooms and
  offices 58 %. The ranges were not widened.
- **In the exam it was barely better than guessing "no change"**: 8 % at +30 minutes, and
  slightly worse at +60. The average curve alone, which is all a new room has, did worse
  than "no change" at +30 minutes there (1.040 against 0.984 °C).
- The decision to ship was fixed before the exam and looks at +30 minutes only.

### What the dashboard shows

Decided after the exam (PRD FR-21). The calculation and these rules are in
`dashboard/src/forecast/`.

- **A new room:** no number during its first 3 AC sessions, only that AURA is still learning
  this room. The average curve was too weak in the exam.
- **Only +30 minutes, with its range**, and nothing in the first 10 minutes after the AC
  turned on. +60 minutes is not shown.
- **Only from this room:** when none of the stored sessions reaches from the current minute to
  30 minutes later, the page shows no forecast row, never the average of other homes.
- **"Minutes left" stays off.** The [test in one room](#test-in-one-room) collects evidence
  about it: AURA sends a reading every 15 seconds, much finer than the 15 minutes of Hanoi.

**What the forecast does not know:** the heat outside, open doors, the people in the room,
the set temperature, and whether the AC is broken.

**Using it.** [`forecast(...)`](src/cooling/forecast.py) reads
[forecast.json](forecast.json) (the average curve, the range widths and the rule for
minutes left). It takes the minutes since the AC turned on, the temperature now, and the
temperatures of the earlier sessions of the room, in time order, from 15 minutes before each
turn-on.
[forecast_cases.json](forecast_cases.json) holds made-up inputs and their outputs, to test
a second implementation against. AURA keeps the last 3 AC sessions on the device, from the moment the AC turned on: one
temperature every 5 minutes ([SCHEMA.md](../../docs/specs/SCHEMA.md) section 3.7).

`forecast.json` holds summaries of the Hanoi data, which is CC BY 4.0: see
[Credits](#credits).

## Test in one room

Does the forecast work in a real bedroom? The rules are in
[ROOM_TEST_PLAN.md](ROOM_TEST_PLAN.md), fixed before any data existed, and the page for the
people who help is [ROOM_TEST_GUIDE.md](ROOM_TEST_GUIDE.md). The room is recorded with
`npm run record:room` ([dashboard](../../dashboard/README.md)), then scored, in PowerShell
from the repository root:

```powershell
$env:PYTHONPATH = "ai/cooling/src"
.\.venv\Scripts\python.exe -m cooling.room_test --data C:\aura-room-data --out C:\aura-room-report
```

The report, `ROOM_TEST_REPORT.md`, goes to `--out`, which must be outside the repository: no
recording and no report of a room belongs here. M2 is compared when
`ai/cooling/out/model/weights_M2.json` exists (step `cooling.train` above). One room never
changes `forecast.json`.

## Limits

- The numbers can look better than real use. The AC labels in both datasets were made with
  help from room temperature, so the start was chosen by people or programs that knew what
  the temperature did next. This is why the main number is not measured at the start.
- The model cannot tell whether an AC is broken.
- The dashboard shows no number in the first 10 minutes. (`forecast()` itself gives
  temperatures from minute 0 and never minutes left before minute 10.)
- Only sessions with at least 30 minutes of AC on are examples.
- The exam data has a defect that was found after the exam: the files for late May hold the
  same readings as the June files, stamped hours away, by a different amount at each
  measuring point. The files were joined as planned and nothing was changed afterwards. One
  of the 794 sessions holds a temperature or humidity on which the files disagree; where
  they disagree about the AC, its status is unknown and no session can start.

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
