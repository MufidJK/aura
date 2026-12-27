# Cooling forecast: plan of the final exam

Written before the Philippine file was opened by this code. The first part is the text of
the task, word for word, except that the folder of the data file on the computer is left
out. The second part says how the code reads it where the text leaves a choice.

## The text

**First**, write and test the reader on made-up files, freeze everything above, and write
`ai/cooling/EXAM_PLAN.md` with the text of this section. **Only then** open
`filipina-ac.zip`. The program refuses to run the exam when `forecast.json` or
`EXAM_PLAN.md` is missing.

What is known about the file from the earlier trial:

- Only the workbooks with `Matched` in the name matter. The measuring point is in brackets
  in the file name, for example `(808-2)`. There are 8 points in 4 rooms: 801, 802, 808,
  809. The room is the `home`, the point is the `room`. Read `.xlsx` with one extra pinned
  package if needed.
- Columns: `MatchedDates`, `PowerValues`, and `Temperature_X` and `RelativeHumidity_X`,
  where the ending `_A`, `_B`, or `_C` differs by file and may be missing. Every 5 minutes.
- The files of one point overlap in time. Join them and use the cleaning rules of stage 1.
- The AC is on when the power is above 20. All other rules are those of stage 1 for
  5-minute data. The earlier trial found 1,085 sessions with looser rules, so expect
  somewhat fewer.
- Several air conditioners can work in one room, so a room may already be cooling when one
  point turns on. Do not correct for it. Say it in the report.

What is computed:

1. The main number and the numbers for +15 and +60 minutes, for "this room before" and the
   other three simple guesses. M1 and M2, trained on Hanoi, are information only.
2. How often the range holds, and section 4: how often minutes are shown and how often they
   are right.
3. Everything per measuring point first, then per room, then over the 4 rooms. With 4
   rooms, give no statement about "most homes".

What follows from it, decided now:

- The result is published as it is, good or bad, and changes nothing in `forecast.json`.
- If "this room before" is not better than "no change" on the main number, we do not ship
  the feature, and you say so in the first sentence.
- If fewer than 60 % of the shown times are right, "minutes left" is switched off in the
  dashboard, and only the temperature is shown.
- If the reader fails, you may correct the **reader** and run again. Report every such
  correction. Never change a rule or a number of the forecast.

## How the code reads it

**Already known when this was written.** The rule for "minutes left", fixed on Hanoi, chose
no width for either target: no width was right for 75 % of the shown times. So the frozen
`forecast.json` never shows a time, the exam will show none, and the 60 % line cannot be
judged there.

- **Main number:** average absolute error at +30 minutes, at moments 10 to 24 minutes after
  the AC turned on. "Better than no change" means strictly lower. +15 and +60 are given for
  the same moments, and for all moments in a second table.
- **Averaging:** inside each measuring point, then over the points of a room, then over the
  4 rooms. This also holds for how often the range holds and for the shares of shown and
  right times.
- **The 60 % line:** counted over the shown times of both targets together. Each target is
  also reported alone.
- **AC status:** on where the power is strictly above 20, off where it is 20 or less, unknown
  where it is missing. `on_time` is the first "on" reading.
- **Stage 1 rules for 5-minute data:** as for Hyderabad. An off gap of at most 15 minutes
  stays inside a session, a gap of at most 10 minutes in temperature or humidity is filled,
  a session needs 30 minutes off before and 30 minutes on, and keeps at most 2 hours.
- **Joining the files of a point:** all rows together. Identical rows are removed; different
  values at the same time are averaged, and the AC status is kept only where they agree.
  Times are rounded to the nearest minute. The reader stops when two readings of a point
  are less than 3 minutes apart, or the middle step is not 5 minutes.
- **M1 and M2:** trained on all Hanoi homes with the settings in `CHOICE.json`.
- **"This room before":** the earlier sessions of the same measuring point.

## What is frozen

| File | SHA-256 |
| --- | --- |
| `forecast.json` | `32236480078ebf23e96aa49ac128a0f6112b84ad3bd3f6368343cfaa256b8f52` |
| `forecast_cases.json` | `0e0c1b5e36a914984fe8827458ac4ac3c5e3ce5f622fbbe45fc38ec0e1b88928` |
| `src/cooling/forecast.py` | `e81285855b1a8d654930e331e8573486aee79dc9a09746941a750bfaea3a4878` |
| `src/cooling/exam.py` | `946c7969f5d5b1294637a77e68d2499cccf9c13472d7fcc0a3fe141696d33e51` |
| `src/cooling/philippines.py` | `dcdc342ab4d9c5d35b275a5328f0de5940caa2542a76eb0db52a99bfc72f4e0e` |
