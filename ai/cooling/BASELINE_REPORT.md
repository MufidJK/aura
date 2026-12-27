# Cooling forecast: baseline report (stages 2 and 3)

Written by `python -m cooling.baselines`. Do not edit by hand. Summary numbers only:
the data files stay outside the repository. No model was trained here.

## 1. Read this first: limits

- The numbers can look better than real use. Both AC labels were made with help from room
  temperature, so the moment the AC turned on was chosen by people or programs that knew
  what the temperature did next.
- A model built on this data cannot tell whether an AC is broken: an "AC on" that does not
  cool is rare or removed by construction.
- In Hanoi the start is the first "on" reading, so the true start can be up to 15 minutes
  earlier. In Hyderabad it is the exact minute in the 1-minute AC record.
- The main number is measured from 10 to 24 minutes after the AC turned on, not at the
  start, because the start was chosen by people or programs that knew what the temperature
  did next. The dashboard will show nothing in the first 10 minutes.
- Only sessions with at least 30 minutes of AC on are examples. At "now" AURA cannot know
  which session will be shorter, so real use includes moments that were never scored.
- Hyderabad has no licence stated. It is used only for testing: nothing that ships is
  learned from it and none of its data is republished.
- The locked Philippine file was not used for anything here.

## 2. The main number: +30 minutes, 10 to 24 minutes after the start

### Test A: Hanoi, each home guessed from the other groups

5,280 examples from 48 homes. Error in °C.

| Guess | Average | Middle home | Worst home | Homes where it is the lowest | Homes where the best guess is lower than it |
| --- | --- | --- | --- | --- | --- |
| No change | 0.744 | 0.731 | 1.681 | 3 of 48 | 45 of 48 |
| Same speed | 1.243 | 1.202 | 3.286 | 0 of 48 | 48 of 48 |
| Average curve | 0.395 | 0.384 | 1.039 | 25 of 48 | 20 of 48 |
| This room before | 0.370 | 0.353 | 0.758 | 18 of 48 |  |

Best simple guess: **This room before**, 0.370 °C; it has the lowest error in 18 of 48 homes. To pass, a model needs at most 0.333 °C and a lower error than this guess in at least 25 homes.

### Test B: a new country, Hyderabad, learned from Hanoi only

899 examples from 11 homes. Error in °C.

| Guess | Average | Middle home | Worst home | Homes where it is the lowest | Homes where the best guess is lower than it |
| --- | --- | --- | --- | --- | --- |
| No change | 0.912 | 0.693 | 1.500 | 0 of 11 | 11 of 11 |
| Same speed | 2.156 | 2.183 | 4.090 | 0 of 11 | 11 of 11 |
| Average curve | 0.478 | 0.358 | 0.909 | 7 of 11 | 4 of 11 |
| This room before | 0.420 | 0.360 | 0.731 | 4 of 11 |  |

Best simple guess: **This room before**, 0.420 °C; it has the lowest error in 4 of 11 homes. To pass, a model needs at most 0.378 °C and a lower error than this guess in at least 6 homes.

## 3. The pass rule for stage 4

Fixed before any model was built. **On the main number (+30 minutes, 10 to 24 minutes after
the start) the model must have an average error at least 10 % lower than the best simple
guess, and be better than it in more than half of the homes, in test A and in test B.**

## 4. How we measure

An example is one measured reading while the AC is on, 0 to 60 minutes after it turned on.
The answer is the temperature change to 15, 30 and 60 minutes later. It exists only when
that later reading was measured and the AC stayed on in between.

| Guess | What it says |
| --- | --- |
| No change | The temperature stays as it is now. |
| Same speed | The change of the last 15 minutes goes on. |
| Average curve | The average change in other homes at the same minute since the start and the same distance ahead. Each home gives its mean first. |
| This room before | The average change of the last 3 sessions of the same room at the same minute. Where no earlier session reaches that far, the average curve. |

- Error: the average absolute error in °C, computed per home, then over the homes. A cell
  reads "average / middle home / worst home".
- All four guesses are scored on exactly the same examples.
- Hanoi has readings only every 15 minutes, so its curve is learned at minutes 0, 15, 30, 45
  and 60. Between them it is read on a straight line. In Hyderabad this applies to the
  average curve (test B) and to the earlier sessions of the same room.
- In test B, "this room before" uses earlier sessions of the Hyderabad room itself, as AURA
  could.

**The groups of test A** (seed 2026; homes are ordered by the SHA-256 of "seed:home" and dealt into 5 groups). Both rooms of a home are in its group. Stage 4 must use these groups.

| Group | Homes | Which |
| --- | --- | --- |
| 1 | 10 | HN-AP04, HN-AP07, HN-AP12, HN-AP13, HN-AP24, HN-AP27, HN-AP37, HN-AP42, HN-AP45, HN-AP48 |
| 2 | 10 | HN-AP08, HN-AP11, HN-AP15, HN-AP17, HN-AP18, HN-AP21, HN-AP22, HN-AP35, HN-AP41, HN-AP44 |
| 3 | 10 | HN-AP02, HN-AP09, HN-AP10, HN-AP16, HN-AP26, HN-AP29, HN-AP31, HN-AP34, HN-AP38, HN-AP47 |
| 4 | 9 | HN-AP05, HN-AP20, HN-AP23, HN-AP25, HN-AP28, HN-AP30, HN-AP32, HN-AP36, HN-AP49 |
| 5 | 9 | HN-AP01, HN-AP03, HN-AP06, HN-AP14, HN-AP19, HN-AP33, HN-AP40, HN-AP43, HN-AP46 |

## 5. Examples

|  | Hanoi | Hyderabad |
| --- | --- | --- |
| Sessions (stage 1) | 5,434 | 330 |
| Sessions with at least one example | 5,434 | 330 |
| Homes with an example | 48 | 11 |
| Examples | 26,637 | 3,850 |
| Examples 0-9 minutes after the start | 5,434 | 660 |
| Examples 10-24 minutes after the start | 5,434 | 990 |
| Examples 25-39 minutes after the start | 5,434 | 979 |
| Examples 40-60 minutes after the start | 10,335 | 1,221 |
| Sessions with no temperature before the AC turned on | 0 | 0 |
| Moments where the temperature was not measured | 0 | 0 |
| Moments where a needed reading is more than 15 minutes old | 0 | 0 |

## 6. Missing answers

| Distance | Minutes since the start | Hanoi | Hyderabad |
| --- | --- | --- | --- |
| +15 min | all | 637 of 26,637 (2.4%) | 197 of 3,850 (5.1%) |
| +15 min | 0-9 | 0 of 5,434 (0.0%) | 0 of 660 (0.0%) |
| +15 min | 10-24 | 0 of 5,434 (0.0%) | 11 of 990 (1.1%) |
| +15 min | 25-39 | 154 of 5,434 (2.8%) | 80 of 979 (8.2%) |
| +15 min | 40-60 | 483 of 10,335 (4.7%) | 106 of 1,221 (8.7%) |
| +30 min | all | 1,486 of 26,637 (5.6%) | 455 of 3,850 (11.8%) |
| +30 min | 0-9 | 0 of 5,434 (0.0%) | 11 of 660 (1.7%) |
| +30 min | 10-24 | 154 of 5,434 (2.8%) | 91 of 990 (9.2%) |
| +30 min | 25-39 | 379 of 5,434 (7.0%) | 161 of 979 (16.4%) |
| +30 min | 40-60 | 953 of 10,335 (9.2%) | 192 of 1,221 (15.7%) |
| +60 min | all | 3,632 of 26,637 (13.6%) | 1,020 of 3,850 (26.5%) |
| +60 min | 0-9 | 379 of 5,434 (7.0%) | 122 of 660 (18.5%) |
| +60 min | 10-24 | 637 of 5,434 (11.7%) | 234 of 990 (23.6%) |
| +60 min | 25-39 | 849 of 5,434 (15.6%) | 291 of 979 (29.7%) |
| +60 min | 40-60 | 1,767 of 10,335 (17.1%) | 373 of 1,221 (30.5%) |

An answer is missing when the session ended first (the AC turned off, data stopped, or 2 hours
were over) or the later reading was not measured. Answers far ahead exist only for long
sessions, so the distances are not measured on the same sessions.

## 7. How often "this room before" is the average curve

| Test | Distance | Scored examples | No earlier session | Earlier sessions too short | Together |
| --- | --- | --- | --- | --- | --- |
| A | +15 min | 26,000 | 1.5% | 0.3% | 1.9% |
| A | +30 min | 25,151 | 1.5% | 0.6% | 2.1% |
| A | +60 min | 23,005 | 1.4% | 1.6% | 3.0% |
| B | +15 min | 3,653 | 3.3% | 0.7% | 4.0% |
| B | +30 min | 3,395 | 3.2% | 1.4% | 4.7% |
| B | +60 min | 2,830 | 2.9% | 4.8% | 7.7% |

## 8. Results by distance, minutes since the start and earlier sessions

Rows with 0, 1 to 2 and 3 or more earlier sessions hold different moments and often
different homes, so compare the guesses inside one row first. With 0 earlier sessions
"this room before" is the average curve by definition.

### Test A: Hanoi, each home guessed from the other groups

#### Test A, +15 minutes

| Earlier sessions | Minutes since the start | Homes | Examples | No change | Same speed | Average curve | This room before |
| --- | --- | --- | --- | --- | --- | --- | --- |
| all | 0-9 | 48 | 5,434 | 0.96 / 0.93 / 2.16 | 0.78 / 0.75 / 2.00 | 0.41 / 0.39 / 1.30 | 0.31 / 0.28 / 0.68 |
| all | 10-24 | 48 | 5,434 | 0.48 / 0.44 / 1.03 | 0.54 / 0.52 / 1.44 | 0.27 / 0.25 / 0.66 | 0.25 / 0.26 / 0.49 |
| all | 25-39 | 48 | 5,280 | 0.32 / 0.31 / 0.68 | 0.31 / 0.30 / 0.70 | 0.22 / 0.21 / 0.49 | 0.23 / 0.22 / 0.45 |
| all | 40-60 | 48 | 9,852 | 0.26 / 0.24 / 0.48 | 0.26 / 0.23 / 0.72 | 0.21 / 0.19 / 0.52 | 0.24 / 0.22 / 0.73 |
| 0 | 0-9 | 48 | 85 | 0.89 / 0.85 / 2.55 | 0.77 / 0.60 / 3.30 | 0.39 / 0.36 / 1.61 | 0.39 / 0.36 / 1.61 |
| 0 | 10-24 | 48 | 85 | 0.44 / 0.40 / 1.00 | 0.53 / 0.45 / 1.55 | 0.28 / 0.26 / 0.66 | 0.28 / 0.26 / 0.66 |
| 0 | 25-39 | 48 | 81 | 0.28 / 0.25 / 0.70 | 0.31 / 0.27 / 0.85 | 0.17 / 0.15 / 0.45 | 0.17 / 0.15 / 0.45 |
| 0 | 40-60 | 48 | 148 | 0.24 / 0.20 / 0.75 | 0.25 / 0.20 / 1.25 | 0.20 / 0.16 / 0.77 | 0.20 / 0.16 / 0.77 |
| 1-2 | 0-9 | 45 | 151 | 0.95 / 0.93 / 2.80 | 0.77 / 0.70 / 2.73 | 0.37 / 0.35 / 1.86 | 0.30 / 0.29 / 0.73 |
| 1-2 | 10-24 | 45 | 151 | 0.47 / 0.40 / 1.30 | 0.55 / 0.48 / 1.65 | 0.29 / 0.24 / 0.96 | 0.27 / 0.23 / 0.62 |
| 1-2 | 25-39 | 45 | 143 | 0.32 / 0.30 / 0.70 | 0.30 / 0.27 / 0.93 | 0.22 / 0.22 / 0.46 | 0.23 / 0.21 / 0.60 |
| 1-2 | 40-60 | 45 | 270 | 0.26 / 0.21 / 0.85 | 0.24 / 0.20 / 1.00 | 0.22 / 0.20 / 0.86 | 0.26 / 0.22 / 0.89 |
| 3+ | 0-9 | 43 | 5,198 | 1.01 / 0.96 / 2.05 | 0.82 / 0.76 / 1.87 | 0.40 / 0.36 / 1.21 | 0.28 / 0.27 / 0.64 |
| 3+ | 10-24 | 43 | 5,198 | 0.51 / 0.50 / 1.05 | 0.54 / 0.53 / 1.42 | 0.26 / 0.23 / 0.63 | 0.25 / 0.25 / 0.52 |
| 3+ | 25-39 | 43 | 5,056 | 0.33 / 0.31 / 0.69 | 0.33 / 0.31 / 0.70 | 0.23 / 0.21 / 0.52 | 0.24 / 0.22 / 0.62 |
| 3+ | 40-60 | 43 | 9,434 | 0.25 / 0.23 / 0.48 | 0.26 / 0.24 / 0.69 | 0.21 / 0.19 / 0.44 | 0.24 / 0.22 / 0.54 |

#### Test A, +30 minutes

| Earlier sessions | Minutes since the start | Homes | Examples | No change | Same speed | Average curve | This room before |
| --- | --- | --- | --- | --- | --- | --- | --- |
| all | 0-9 | 48 | 5,434 | 1.40 / 1.32 / 2.88 | 1.08 / 1.03 / 2.59 | 0.57 / 0.52 / 1.66 | 0.41 / 0.40 / 0.84 |
| all | 10-24 | 48 | 5,280 | 0.74 / 0.73 / 1.68 | 1.24 / 1.20 / 3.29 | 0.40 / 0.38 / 1.04 | 0.37 / 0.35 / 0.76 |
| all | 25-39 | 48 | 5,055 | 0.51 / 0.48 / 1.17 | 0.64 / 0.60 / 1.72 | 0.35 / 0.33 / 0.84 | 0.35 / 0.34 / 0.74 |
| all | 40-60 | 48 | 9,382 | 0.40 / 0.36 / 0.84 | 0.47 / 0.45 / 1.19 | 0.31 / 0.27 / 0.67 | 0.33 / 0.29 / 0.86 |
| 0 | 0-9 | 48 | 85 | 1.29 / 1.30 / 3.55 | 1.12 / 0.90 / 5.85 | 0.54 / 0.55 / 2.17 | 0.54 / 0.55 / 2.17 |
| 0 | 10-24 | 48 | 81 | 0.68 / 0.65 / 1.30 | 1.05 / 1.00 / 2.20 | 0.33 / 0.30 / 0.85 | 0.33 / 0.30 / 0.85 |
| 0 | 25-39 | 48 | 77 | 0.44 / 0.45 / 1.20 | 0.62 / 0.60 / 1.60 | 0.30 / 0.25 / 0.81 | 0.30 / 0.25 / 0.81 |
| 0 | 40-60 | 47 | 139 | 0.33 / 0.30 / 1.05 | 0.40 / 0.35 / 1.02 | 0.24 / 0.21 / 0.82 | 0.24 / 0.21 / 0.82 |
| 1-2 | 0-9 | 45 | 151 | 1.36 / 1.30 / 4.05 | 1.04 / 0.90 / 3.90 | 0.55 / 0.46 / 2.67 | 0.38 / 0.32 / 1.09 |
| 1-2 | 10-24 | 45 | 143 | 0.75 / 0.63 / 1.93 | 1.21 / 1.05 / 3.85 | 0.43 / 0.37 / 1.30 | 0.38 / 0.30 / 1.10 |
| 1-2 | 25-39 | 45 | 141 | 0.53 / 0.47 / 1.20 | 0.61 / 0.43 / 2.50 | 0.37 / 0.35 / 1.10 | 0.38 / 0.31 / 1.38 |
| 1-2 | 40-60 | 44 | 246 | 0.40 / 0.31 / 1.16 | 0.46 / 0.41 / 1.99 | 0.34 / 0.28 / 1.21 | 0.39 / 0.30 / 1.60 |
| 3+ | 0-9 | 43 | 5,198 | 1.49 / 1.45 / 2.74 | 1.16 / 1.08 / 2.38 | 0.55 / 0.50 / 1.50 | 0.38 / 0.37 / 0.79 |
| 3+ | 10-24 | 43 | 5,056 | 0.77 / 0.74 / 1.70 | 1.29 / 1.22 / 3.26 | 0.39 / 0.37 / 1.05 | 0.37 / 0.35 / 0.80 |
| 3+ | 25-39 | 43 | 4,837 | 0.53 / 0.50 / 1.19 | 0.69 / 0.64 / 1.65 | 0.35 / 0.33 / 0.85 | 0.36 / 0.35 / 0.94 |
| 3+ | 40-60 | 43 | 8,997 | 0.40 / 0.37 / 0.85 | 0.50 / 0.46 / 1.36 | 0.33 / 0.28 / 0.73 | 0.36 / 0.31 / 0.80 |

#### Test A, +60 minutes

| Earlier sessions | Minutes since the start | Homes | Examples | No change | Same speed | Average curve | This room before |
| --- | --- | --- | --- | --- | --- | --- | --- |
| all | 0-9 | 48 | 5,055 | 1.79 / 1.69 / 3.88 | 1.43 / 1.37 / 2.80 | 0.72 / 0.61 / 2.18 | 0.55 / 0.53 / 1.00 |
| all | 10-24 | 48 | 4,797 | 1.05 / 0.99 / 2.55 | 2.85 / 2.82 / 8.03 | 0.56 / 0.55 / 1.69 | 0.53 / 0.51 / 1.06 |
| all | 25-39 | 48 | 4,585 | 0.75 / 0.74 / 1.85 | 1.42 / 1.33 / 3.39 | 0.52 / 0.48 / 1.36 | 0.50 / 0.47 / 1.11 |
| all | 40-60 | 47 | 8,568 | 0.61 / 0.59 / 1.35 | 1.00 / 0.92 / 3.05 | 0.50 / 0.43 / 1.36 | 0.51 / 0.43 / 1.36 |
| 0 | 0-9 | 48 | 77 | 1.61 / 1.50 / 2.90 | 1.47 / 1.35 / 9.65 | 0.62 / 0.57 / 1.50 | 0.62 / 0.57 / 1.50 |
| 0 | 10-24 | 47 | 71 | 0.95 / 0.90 / 2.10 | 2.40 / 2.30 / 5.70 | 0.45 / 0.40 / 1.15 | 0.45 / 0.40 / 1.15 |
| 0 | 25-39 | 45 | 68 | 0.62 / 0.60 / 2.00 | 1.20 / 1.00 / 3.30 | 0.39 / 0.31 / 1.42 | 0.39 / 0.31 / 1.42 |
| 0 | 40-60 | 42 | 116 | 0.50 / 0.47 / 1.30 | 0.88 / 0.71 / 2.70 | 0.41 / 0.38 / 1.26 | 0.41 / 0.38 / 1.26 |
| 1-2 | 0-9 | 45 | 141 | 1.77 / 1.82 / 4.05 | 1.39 / 1.32 / 5.18 | 0.75 / 0.65 / 2.28 | 0.56 / 0.42 / 1.82 |
| 1-2 | 10-24 | 44 | 129 | 1.08 / 0.95 / 2.60 | 2.87 / 2.80 / 10.40 | 0.67 / 0.55 / 1.87 | 0.68 / 0.59 / 1.80 |
| 1-2 | 25-39 | 41 | 117 | 0.76 / 0.65 / 1.80 | 1.40 / 1.20 / 5.58 | 0.57 / 0.47 / 1.77 | 0.56 / 0.50 / 2.06 |
| 1-2 | 40-60 | 41 | 217 | 0.57 / 0.50 / 2.15 | 0.95 / 0.80 / 4.45 | 0.48 / 0.46 / 2.15 | 0.50 / 0.40 / 2.18 |
| 3+ | 0-9 | 43 | 4,837 | 1.90 / 1.88 / 3.92 | 1.53 / 1.45 / 2.83 | 0.70 / 0.59 / 2.20 | 0.52 / 0.52 / 0.81 |
| 3+ | 10-24 | 43 | 4,597 | 1.07 / 0.99 / 2.59 | 3.00 / 2.87 / 7.81 | 0.57 / 0.52 / 1.71 | 0.53 / 0.50 / 0.93 |
| 3+ | 25-39 | 43 | 4,400 | 0.76 / 0.74 / 1.87 | 1.52 / 1.42 / 3.10 | 0.53 / 0.49 / 1.37 | 0.52 / 0.47 / 1.05 |
| 3+ | 40-60 | 43 | 8,235 | 0.63 / 0.60 / 1.37 | 1.05 / 0.95 / 3.57 | 0.51 / 0.42 / 1.42 | 0.54 / 0.43 / 1.43 |

### Test B: a new country, Hyderabad, learned from Hanoi only

#### Test B, +15 minutes

| Earlier sessions | Minutes since the start | Homes | Examples | No change | Same speed | Average curve | This room before |
| --- | --- | --- | --- | --- | --- | --- | --- |
| all | 0-9 | 11 | 660 | 1.26 / 1.08 / 2.12 | 0.84 / 0.84 / 1.54 | 0.63 / 0.42 / 1.34 | 0.37 / 0.32 / 0.64 |
| all | 10-24 | 11 | 979 | 0.61 / 0.47 / 0.98 | 0.96 / 0.91 / 1.82 | 0.33 / 0.29 / 0.59 | 0.30 / 0.28 / 0.52 |
| all | 25-39 | 11 | 899 | 0.39 / 0.32 / 0.77 | 0.42 / 0.34 / 0.79 | 0.27 / 0.21 / 0.60 | 0.28 / 0.24 / 0.59 |
| all | 40-60 | 11 | 1,115 | 0.31 / 0.23 / 0.66 | 0.34 / 0.25 / 0.75 | 0.25 / 0.18 / 0.59 | 0.29 / 0.22 / 0.76 |
| 0 | 0-9 | 11 | 22 | 1.50 / 1.50 / 2.70 | 0.97 / 1.00 / 1.90 | 0.87 / 0.66 / 1.86 | 0.87 / 0.66 / 1.86 |
| 0 | 10-24 | 11 | 33 | 0.65 / 0.47 / 1.30 | 1.16 / 1.30 / 2.17 | 0.38 / 0.17 / 0.84 | 0.38 / 0.17 / 0.84 |
| 0 | 25-39 | 10 | 30 | 0.36 / 0.32 / 0.80 | 0.58 / 0.38 / 1.50 | 0.27 / 0.15 / 0.78 | 0.27 / 0.15 / 0.78 |
| 0 | 40-60 | 9 | 35 | 0.31 / 0.20 / 0.85 | 0.35 / 0.20 / 1.55 | 0.25 / 0.18 / 0.87 | 0.25 / 0.18 / 0.87 |
| 1-2 | 0-9 | 11 | 44 | 1.38 / 1.27 / 2.70 | 0.69 / 0.60 / 1.23 | 0.67 / 0.63 / 1.88 | 0.37 / 0.30 / 0.87 |
| 1-2 | 10-24 | 11 | 64 | 0.70 / 0.68 / 1.28 | 0.96 / 0.98 / 1.85 | 0.38 / 0.41 / 0.84 | 0.40 / 0.35 / 0.73 |
| 1-2 | 25-39 | 11 | 57 | 0.44 / 0.43 / 0.70 | 0.61 / 0.58 / 1.40 | 0.37 / 0.34 / 0.68 | 0.40 / 0.37 / 1.05 |
| 1-2 | 40-60 | 10 | 71 | 0.38 / 0.38 / 0.71 | 0.49 / 0.40 / 1.10 | 0.31 / 0.32 / 0.69 | 0.34 / 0.30 / 0.97 |
| 3+ | 0-9 | 11 | 594 | 1.23 / 1.04 / 2.11 | 0.85 / 0.84 / 1.60 | 0.62 / 0.41 / 1.34 | 0.36 / 0.30 / 0.65 |
| 3+ | 10-24 | 11 | 882 | 0.60 / 0.48 / 1.00 | 0.95 / 0.89 / 1.82 | 0.32 / 0.26 / 0.61 | 0.29 / 0.27 / 0.52 |
| 3+ | 25-39 | 11 | 812 | 0.39 / 0.31 / 0.79 | 0.40 / 0.35 / 0.80 | 0.26 / 0.20 / 0.63 | 0.27 / 0.22 / 0.61 |
| 3+ | 40-60 | 11 | 1,009 | 0.31 / 0.23 / 0.68 | 0.33 / 0.23 / 0.78 | 0.25 / 0.16 / 0.62 | 0.29 / 0.20 / 0.79 |

#### Test B, +30 minutes

| Earlier sessions | Minutes since the start | Homes | Examples | No change | Same speed | Average curve | This room before |
| --- | --- | --- | --- | --- | --- | --- | --- |
| all | 0-9 | 11 | 649 | 1.74 / 1.41 / 2.95 | 1.65 / 1.57 / 3.42 | 0.83 / 0.53 / 1.81 | 0.53 / 0.48 / 0.84 |
| all | 10-24 | 11 | 899 | 0.91 / 0.69 / 1.50 | 2.16 / 2.18 / 4.09 | 0.48 / 0.36 / 0.91 | 0.42 / 0.36 / 0.73 |
| all | 25-39 | 11 | 818 | 0.57 / 0.52 / 1.06 | 0.87 / 0.73 / 1.53 | 0.37 / 0.29 / 0.85 | 0.40 / 0.34 / 0.94 |
| all | 40-60 | 11 | 1,029 | 0.50 / 0.43 / 1.04 | 0.60 / 0.46 / 1.20 | 0.38 / 0.25 / 0.91 | 0.43 / 0.28 / 1.17 |
| 0 | 0-9 | 11 | 22 | 1.95 / 1.75 / 3.85 | 1.63 / 1.40 / 3.75 | 1.04 / 0.72 / 2.62 | 1.04 / 0.72 / 2.62 |
| 0 | 10-24 | 10 | 30 | 0.86 / 0.77 / 1.90 | 2.73 / 2.67 / 5.23 | 0.47 / 0.31 / 1.22 | 0.47 / 0.31 / 1.22 |
| 0 | 25-39 | 9 | 25 | 0.49 / 0.40 / 1.17 | 0.86 / 0.80 / 2.40 | 0.37 / 0.27 / 1.00 | 0.37 / 0.27 / 1.00 |
| 0 | 40-60 | 8 | 32 | 0.60 / 0.46 / 1.45 | 0.56 / 0.40 / 1.43 | 0.41 / 0.31 / 1.19 | 0.41 / 0.31 / 1.19 |
| 1-2 | 0-9 | 11 | 42 | 1.98 / 1.75 / 3.75 | 1.28 / 1.18 / 2.00 | 0.96 / 0.89 / 2.54 | 0.60 / 0.39 / 1.32 |
| 1-2 | 10-24 | 11 | 57 | 0.99 / 0.88 / 1.60 | 2.35 / 1.73 / 4.67 | 0.60 / 0.69 / 0.97 | 0.57 / 0.61 / 1.02 |
| 1-2 | 25-39 | 10 | 52 | 0.59 / 0.49 / 1.20 | 1.06 / 0.89 / 2.18 | 0.39 / 0.35 / 0.81 | 0.40 / 0.38 / 0.86 |
| 1-2 | 40-60 | 10 | 65 | 0.62 / 0.59 / 1.28 | 0.83 / 0.54 / 1.58 | 0.45 / 0.41 / 1.02 | 0.47 / 0.44 / 0.95 |
| 3+ | 0-9 | 11 | 585 | 1.71 / 1.36 / 2.97 | 1.67 / 1.53 / 3.64 | 0.81 / 0.48 / 1.83 | 0.51 / 0.41 / 0.82 |
| 3+ | 10-24 | 11 | 812 | 0.91 / 0.68 / 1.55 | 2.12 / 2.03 / 3.98 | 0.47 / 0.35 / 0.94 | 0.41 / 0.36 / 0.74 |
| 3+ | 25-39 | 11 | 741 | 0.58 / 0.52 / 1.10 | 0.86 / 0.64 / 1.53 | 0.38 / 0.30 / 0.89 | 0.40 / 0.29 / 0.98 |
| 3+ | 40-60 | 11 | 932 | 0.49 / 0.42 / 1.08 | 0.59 / 0.39 / 1.27 | 0.37 / 0.23 / 0.95 | 0.43 / 0.24 / 1.23 |

#### Test B, +60 minutes

| Earlier sessions | Minutes since the start | Homes | Examples | No change | Same speed | Average curve | This room before |
| --- | --- | --- | --- | --- | --- | --- | --- |
| all | 0-9 | 11 | 538 | 2.19 / 1.82 / 3.79 | 3.58 / 3.13 / 8.40 | 0.88 / 0.47 / 2.29 | 0.66 / 0.60 / 1.41 |
| all | 10-24 | 11 | 756 | 1.27 / 1.11 / 2.13 | 4.75 / 4.65 / 8.82 | 0.60 / 0.37 / 1.33 | 0.58 / 0.42 / 1.47 |
| all | 25-39 | 11 | 688 | 0.92 / 0.80 / 1.83 | 1.82 / 1.37 / 2.94 | 0.59 / 0.41 / 1.46 | 0.60 / 0.36 / 1.72 |
| all | 40-60 | 11 | 848 | 0.81 / 0.70 / 1.65 | 1.06 / 0.79 / 1.83 | 0.58 / 0.41 / 1.41 | 0.61 / 0.37 / 1.65 |
| 0 | 0-9 | 8 | 16 | 2.43 / 2.17 / 4.60 | 3.17 / 2.42 / 8.65 | 1.22 / 1.00 / 3.06 | 1.22 / 1.00 / 3.06 |
| 0 | 10-24 | 8 | 24 | 1.40 / 1.18 / 2.80 | 5.67 / 5.52 / 9.73 | 0.68 / 0.35 / 1.85 | 0.68 / 0.35 / 1.85 |
| 0 | 25-39 | 7 | 19 | 1.04 / 0.83 / 2.43 | 1.75 / 1.67 / 3.03 | 0.71 / 0.51 / 1.84 | 0.71 / 0.51 / 1.84 |
| 0 | 40-60 | 6 | 23 | 1.06 / 0.85 / 2.73 | 1.02 / 0.73 / 2.42 | 0.68 / 0.47 / 2.34 | 0.68 / 0.47 / 2.34 |
| 1-2 | 0-9 | 10 | 34 | 2.40 / 2.19 / 3.97 | 3.05 / 2.71 / 6.43 | 0.95 / 0.76 / 2.40 | 0.75 / 0.74 / 1.59 |
| 1-2 | 10-24 | 10 | 48 | 1.42 / 1.36 / 2.43 | 4.94 / 3.90 / 10.95 | 0.56 / 0.52 / 1.49 | 0.51 / 0.38 / 1.25 |
| 1-2 | 25-39 | 10 | 45 | 0.97 / 0.80 / 2.07 | 2.02 / 1.60 / 4.90 | 0.58 / 0.46 / 1.51 | 0.72 / 0.52 / 1.89 |
| 1-2 | 40-60 | 9 | 50 | 0.96 / 1.02 / 1.92 | 1.85 / 1.10 / 4.05 | 0.69 / 0.66 / 1.55 | 0.83 / 0.78 / 1.52 |
| 3+ | 0-9 | 11 | 488 | 2.16 / 1.77 / 3.89 | 3.61 / 3.08 / 8.60 | 0.86 / 0.45 / 2.38 | 0.63 / 0.56 / 1.47 |
| 3+ | 10-24 | 11 | 684 | 1.26 / 1.01 / 2.20 | 4.69 / 4.43 / 8.59 | 0.60 / 0.37 / 1.42 | 0.58 / 0.41 / 1.56 |
| 3+ | 25-39 | 11 | 624 | 0.91 / 0.79 / 1.89 | 1.81 / 1.25 / 3.06 | 0.59 / 0.42 / 1.51 | 0.60 / 0.34 / 1.80 |
| 3+ | 40-60 | 11 | 775 | 0.79 / 0.69 / 1.67 | 1.02 / 0.77 / 1.82 | 0.57 / 0.41 / 1.44 | 0.60 / 0.33 / 1.70 |

## 9. Looked at by hand

A note written by hand by the AI agent that wrote stages 2 and 3. The script repeats it and
does not recompute it, so it describes the source files listed in DATA_REPORT.md and the
rules above.

### The 10 largest errors of the best simple guess

These are "this room before" on the main number.

**Hanoi (test A).** 10 different sessions in 7 homes. In 7 of them the room is warmer 30
minutes later than at "now", although the label still says on: the temperature falls, then
climbs back, and every guess expected more cooling. The other 3 are falls much larger than
usual, 2 to 4 °C in 30 minutes, one of them from an unusually hot room.

**Hyderabad (test B).** Only 6 sessions in 2 homes, because one session gives several
examples at 10 to 24 minutes; one home has 8 of the 10. Three examples come from one session
whose cooling pauses and then falls several degrees more. Three come from two sessions that
cool far less than the earlier sessions of that room. Four are rooms that warm again while
still labelled on.

The data does not say why. Settings, a fan, a door, sun or a wrong "on" label are all
possible, and AURA cannot see most of them either. Among the worst 5 % of examples, 39 %
(Hanoi) and 45 % (Hyderabad) are warmer after 30 minutes, against 5 % of all examples.

On these 10, "this room before" is further off than the average curve (2.8 against 1.9 °C in
Hanoi, 2.9 against 1.8 °C in Hyderabad): three earlier sessions can be unusual themselves.
The 10 were picked by the error of "this room before", so this overstates the difference.

### The two starts do not line up in test B

The Hanoi curve expects less cooling than Hyderabad shows: over 30 minutes it is short by
0.55 °C at 0 to 9 minutes after the start and by 0.20 °C at 10 to 24 minutes (guess minus
truth, per home, then averaged). "This room before" has almost no such lean, because it
learns from the same room. A likely reason is that minute 0 in Hanoi is the first "on"
reading, later in the cooling than the exact on time in Hyderabad. The data cannot prove it.
