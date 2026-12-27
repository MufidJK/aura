# Cooling forecast: the final exam

Written by `python -m cooling.exam`. Do not edit by hand. Summary numbers only: the data
files stay outside the repository. The plan was written first:
[EXAM_PLAN.md](EXAM_PLAN.md).

## 1. The answer

**The cooling forecast ships**: on the main number of the exam (+30 minutes, 10 to 24 minutes after the AC turned on), this room before was off by 0.909 °C on average and no change by 0.984 °C.

**"Minutes left" is never shown.** On Hanoi no width of the limits was right for 75 % of the shown times, for either target, so the frozen forecast.json shows no time and the exam has none to judge. The dashboard shows only the temperature.

## 2. What this exam is, and is not

Its rooms are classrooms and offices, not bedrooms. Before this work, the column names and
value ranges of 3 rooms were read to check the zip, and an early trial, separate from this
code, trained and tested other models on this dataset (random forest at +30 minutes:
1.08 °C, average curve: 1.31 °C). It is still a useful final exam, because no choice in this
code is made with it, but it is not a completely unseen one.

- The exam has 4 rooms and 8 measuring points. That is too few to say anything about most
  rooms or homes.
- Several air conditioners can work in one room, so a room may already be cooling when one
  measuring point turns on. This is not corrected for.
- The AC status is "power above 20" at that measuring point, a reading every 5 minutes. The
  other two datasets have labels made with help from room temperature; this one does not.
- Every number of the exam is averaged per measuring point first, then per room, then over
  the 4 rooms. Errors are average absolute errors in °C.
- "This room before" uses earlier sessions of the same measuring point.

## 3. Main number and the other distances: 10 to 24 minutes after the start

The main number is the +30 minutes column.

| Guess or model | +15 min | +30 min | +60 min |
| --- | --- | --- | --- |
| No change | 0.747 | 0.984 | 1.425 |
| Same speed | 1.167 | 2.539 | 5.414 |
| Average curve | 0.754 | 1.040 | 1.506 |
| This room before | 0.648 | 0.909 | 1.438 |
| M1 adaptive curve (information only) | 0.689 | 0.970 | 1.395 |
| M2 adaptive linear (information only) | 0.646 | 0.871 | 1.261 |

All moments, 0 to 60 minutes after the start:

| Guess or model | +15 min | +30 min | +60 min |
| --- | --- | --- | --- |
| No change | 0.697 | 1.019 | 1.298 |
| Same speed | 0.839 | 1.636 | 3.198 |
| Average curve | 0.713 | 1.054 | 1.370 |
| This room before | 0.650 | 0.977 | 1.355 |
| M1 adaptive curve (information only) | 0.657 | 0.972 | 1.265 |
| M2 adaptive linear (information only) | 0.626 | 0.900 | 1.176 |

M1 and M2 were trained on Hanoi with the settings of CHOICE.json. They are information only
and change nothing.

## 4. Tests A, B and the exam side by side

The same code and the same `forecast()` for all three. Errors at 10 to 24 minutes after the
start. Tests A and B average per home first, then over homes.

|  | A: Hanoi homes never seen | B: Hyderabad | Exam: Philippines |
| --- | --- | --- | --- |
| Homes (exam: rooms) | 48 | 11 | 4 |
| Moments | 26,637 | 3,850 | 9,910 |
| +15 min error, this room before (°C) | 0.255 | 0.298 | 0.648 |
| +15 min error, no change (°C) | 0.485 | 0.606 | 0.747 |
| +30 min error, this room before (°C) | 0.370 | 0.420 | 0.909 |
| +30 min error, no change (°C) | 0.744 | 0.912 | 0.984 |
| +60 min error, this room before (°C) | 0.529 | 0.581 | 1.438 |
| +60 min error, no change (°C) | 1.051 | 1.275 | 1.425 |
| +30 min range holds (aim 80 %) | 80% | 75% | 58% |
| Minutes left shown, share of moments | 0.0% | 0.0% | 0.0% |
| Shown times that are right | no case | no case | no case |

## 5. How often the range holds

The range is meant to hold the true temperature 8 times out of 10. Its widths were learned
on Hanoi and are not changed.

| Distance | Moments | A: Hanoi homes never seen | B: Hyderabad | Exam: Philippines |
| --- | --- | --- | --- | --- |
| +15 min | all | 81% | 77% | 60% |
| +15 min | 10-24 min | 82% | 78% | 58% |
| +30 min | all | 80% | 75% | 58% |
| +30 min | 10-24 min | 80% | 75% | 58% |
| +60 min | all | 81% | 77% | 57% |
| +60 min | 10-24 min | 79% | 78% | 54% |

## 6. Minutes left

The time to a target is a span, from the cool limit of the predicted curve to the warm
limit. It is shown only if the warm limit reaches the target within 60 minutes, never in the
first 10 minutes. A shown time is right when the middle estimate is at most 10 minutes from
the real moment. The narrowest limits (5, 8 or 9 times out of 10) that are right for at
least 75 % of the shown times are taken, for each target alone.

### Fixed on Hanoi (test A), before the exam

| Target | Limits | Shown, all moments | Shown, from minute 10 | Right | Shown times | Left out | Homes with a judged time |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 1 °C below now | 5 of 10 | 7.0% | 8.8% | 37.1% | 2,201 | 201 | 40 |
| 1 °C below now | 8 of 10 | 2.6% | 3.2% | 35.5% | 892 | 69 | 30 |
| 1 °C below now | 9 of 10 | 1.2% | 1.5% | 40.3% | 471 | 32 | 19 |
| 2 °C below now | 5 of 10 | 0.7% | 0.8% | 24.8% | 293 | 40 | 11 |
| 2 °C below now | 8 of 10 | 0.3% | 0.3% | 45.5% | 107 | 14 | 6 |
| 2 °C below now | 9 of 10 | 0.1% | 0.1% | 61.5% | 33 | 4 | 3 |

**Chosen:** 1 °C: never shown; 2 °C: never shown.

Hanoi has readings only every 15 minutes, so the real moment is known only in steps of 15
minutes there and is recorded up to 15 minutes late.

### With the frozen rule

"Left out" counts shown times whose session ended too early to know the truth. The column of
test A is the data the rule was chosen on.

| Target | Test | Shown, all moments | Shown, from minute 10 | Right | Shown times | Left out |
| --- | --- | --- | --- | --- | --- | --- |
| 1 °C below now | A: Hanoi homes never seen | 0.0% | 0.0% | no case | 0 | 0 |
| 1 °C below now | B: Hyderabad | 0.0% | 0.0% | no case | 0 | 0 |
| 1 °C below now | Exam: Philippines | 0.0% | 0.0% | no case | 0 | 0 |
| 2 °C below now | A: Hanoi homes never seen | 0.0% | 0.0% | no case | 0 | 0 |
| 2 °C below now | B: Hyderabad | 0.0% | 0.0% | no case | 0 | 0 |
| 2 °C below now | Exam: Philippines | 0.0% | 0.0% | no case | 0 | 0 |
| Both together | A: Hanoi homes never seen | 0.0% | 0.0% | no case | 0 | 0 |
| Both together | B: Hyderabad | 0.0% | 0.0% | no case | 0 | 0 |
| Both together | Exam: Philippines | 0.0% | 0.0% | no case | 0 | 0 |

## 7. What follows, decided before the exam

1. *The result is published as it is and changes nothing in forecast.json.* **Applies.** This report is what the script wrote, and the exam only read forecast.json.
2. *If this room before is not better than no change on the main number, the feature does not ship.* **Did not happen**: it is better.
3. *If fewer than 60 % of the shown times are right, minutes left is switched off.* **Not triggered, and nothing to switch off**: no time was shown in the exam. The rule fixed on Hanoi already keeps every time hidden.

## 8. The data and the reader

|  | Count |
| --- | --- |
| Workbooks read | 19 |
| Measuring points, rooms | 8, 4 |
| Rows after joining and cleaning | 386,061 |
| Rows that were in two files or twice | 160,580 |
| Times with two rows that differ (mean used) | 25,323 |
| Rows without a time (dropped) | 143 |
| Cells that are not numbers (made missing) | 0 |
| Temperature outside 10 to 45 °C (made missing) | 7 |
| Humidity outside 1 to 100 % (made missing) | 2 |
| Temperature values left missing | 49,574 |
| Rows with unknown AC status | 67,823 |
| AC sessions | 794 |
| Sessions that never go below their start temperature | 176 |
| Moments scored | 9,910 |
| Starts left out: off before too short | 70 |
| Starts left out: off before unknown | 738 |
| Starts left out: too short | 165 |

**Corrections of the reader after the file was opened:**

1. One workbook writes a missing time as the text `NaN-NaN-NaN NaN:NaN`, and the reader stopped on it. It now takes exactly this text as a row without a time, which is dropped and counted. This was found before any forecast was computed on this data. The reader was then run alone, to see that it reads the whole file, and the exam was run.

## 9. Files

| File | SHA-256 |
| --- | --- |
| forecast.json | `32236480078ebf23e96aa49ac128a0f6112b84ad3bd3f6368343cfaa256b8f52` |
| EXAM_PLAN.md | `548e33583dbafaa34aab1874c8b97e75c997f687dbf38ebf44fef67d92938ff0` |
| filipina-ac.zip | `80f0984d5350bd6f5544ad5b881c710d49b197ef5c31eb762df7ee25af20a147` |

The data file matches the expected SHA-256.
