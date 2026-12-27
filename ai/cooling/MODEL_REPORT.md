# Cooling forecast: model report (stage 4)

Written by `python -m cooling.train`. Do not edit by hand. Summary numbers only: the
data files and the trained weights stay outside the repository. The locked Philippine
file was not used.

## 1. The answer

The chosen model, M2 adaptive linear, **did not pass**: test A 0.314 °C (at most 0.333 °C) and better than this room before in 48 of 48 homes (needs 25); test B 0.396 °C (at most 0.378 °C) and better in 8 of 11 homes (needs 6).

**What we ship:** This room before, with the average curve for a new room.

## 2. Limits of the data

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
- Test B has only 11 homes, so one home moves its average and its count a lot.
- Hanoi has readings only every 15 minutes. The real time to a target is therefore known
  only in steps of 15 minutes there, which makes "within 10 minutes" hard to reach.
- The range widths and every setting come from Hanoi. Nothing was fitted to a second country.
- M2 and M3 use the temperature itself, so a sensor that reads too warm or too cold changes
  what they say (section 8).
- The models do not know the set temperature, fan speed, outdoor weather, sun, doors or the
  size of the room. Neither does AURA today.

## 3. The models and the choice

- **M1, adaptive curve.** The average curve of the training homes. After every session of
  the room it moves towards that room (Bayesian updating). How far depends on how much rooms
  differ and how much sessions of one room differ, both measured on training homes.
- **M2, adaptive linear model.** Ridge regression on the inputs and "this room before", then
  the same room correction on what it still gets wrong.
- **M3, boosted trees.** A small gradient boosting model on the same inputs.

The room correction uses only sessions of the same room that ended before the current one
started. Every home counts the same in training.

| Model | Test A main number (°C) | Settings tried | Settings for all Hanoi homes |
| --- | --- | --- | --- |
| M1 adaptive curve | 0.352 | 1 | none |
| M2 adaptive linear | 0.314 | 6 | alpha 1.0 |
| M3 boosted trees | 0.318 | 12 | loss squared_error, max_leaf_nodes 15, max_iter 200 |

Tried for M2: ridge penalty alpha 0.0001, 0.001, 0.01, 0.1, 0.3, 1.0. Tried for M3: loss squared or absolute error, 4, 8 or 15 leaves, 100 or 200 trees, with learning rate 0.05 and at least 100 examples in a leaf.

In test A each test group's settings were chosen with the other four groups only, split again by home, on the main number:

| Test group of A | M2 adaptive linear | M3 boosted trees |
| --- | --- | --- |
| 1 | alpha 0.3 | loss squared_error, max_leaf_nodes 15, max_iter 100 |
| 2 | alpha 0.3 | loss squared_error, max_leaf_nodes 8, max_iter 200 |
| 3 | alpha 0.3 | loss absolute_error, max_leaf_nodes 15, max_iter 200 |
| 4 | alpha 0.0001 | loss absolute_error, max_leaf_nodes 15, max_iter 100 |
| 5 | alpha 1.0 | loss absolute_error, max_leaf_nodes 15, max_iter 200 |

**Choice rule:** the lowest main number in test A; a simpler model at most 0.01 °C worse is taken instead (M1 is the simplest, then M2, then M3). **Chosen: M2 adaptive linear.** It was written to CHOICE.json before test B ran.

## 4. Main number: +30 minutes, 10 to 24 minutes after the start

### Test A: Hanoi, homes never seen

5,280 examples from 48 homes. Error in °C.

| Guess or model | Average | Middle home | Worst home | Homes where it is the lowest | Homes better than this room before |
| --- | --- | --- | --- | --- | --- |
| No change | 0.744 | 0.731 | 1.681 | 0 of 48 | 3 of 48 |
| Same speed | 1.243 | 1.202 | 3.286 | 0 of 48 | 0 of 48 |
| Average curve | 0.395 | 0.384 | 1.039 | 1 of 48 | 25 of 48 |
| This room before | 0.370 | 0.353 | 0.758 | 0 of 48 |  |
| M1 adaptive curve | 0.352 | 0.353 | 0.738 | 6 of 48 | 34 of 48 |
| M2 adaptive linear | 0.314 | 0.318 | 0.649 | 18 of 48 | 48 of 48 |
| M3 boosted trees | 0.318 | 0.308 | 0.654 | 23 of 48 | 46 of 48 |

Head to head, in how many of 48 homes the row beats the column:

| Lower error than → | Average curve | This room before | M1 adaptive curve | M2 adaptive linear | M3 boosted trees |
| --- | --- | --- | --- | --- | --- |
| Average curve |  | 25 | 7 | 2 | 4 |
| This room before | 20 |  | 11 | 0 | 2 |
| M1 adaptive curve | 38 | 34 |  | 12 | 9 |
| M2 adaptive linear | 46 | 48 | 36 |  | 20 |
| M3 boosted trees | 44 | 46 | 39 | 28 |  |

### Test B: Hyderabad, learned from Hanoi

899 examples from 11 homes. Error in °C. Only the chosen model counts; the other two models are shown as **information only** and did not change the choice.

| Guess or model | Average | Middle home | Worst home | Homes where it is the lowest | Homes better than this room before |
| --- | --- | --- | --- | --- | --- |
| No change | 0.912 | 0.693 | 1.500 | 0 of 11 | 0 of 11 |
| Same speed | 2.156 | 2.183 | 4.090 | 0 of 11 | 0 of 11 |
| Average curve | 0.478 | 0.358 | 0.909 | 3 of 11 | 7 of 11 |
| This room before | 0.420 | 0.360 | 0.731 | 0 of 11 |  |
| M1 adaptive curve | 0.384 | 0.340 | 0.632 | 4 of 11 | 10 of 11 |
| M2 adaptive linear | 0.396 | 0.358 | 0.678 | 4 of 11 | 8 of 11 |
| M3 boosted trees | 0.509 | 0.498 | 0.900 | 0 of 11 | 2 of 11 |

Head to head, in how many of 11 homes the row beats the column:

| Lower error than → | Average curve | This room before | M1 adaptive curve | M2 adaptive linear | M3 boosted trees |
| --- | --- | --- | --- | --- | --- |
| Average curve |  | 7 | 3 | 5 | 7 |
| This room before | 4 |  | 1 | 3 | 9 |
| M1 adaptive curve | 8 | 10 |  | 6 | 11 |
| M2 adaptive linear | 6 | 8 | 5 |  | 11 |
| M3 boosted trees | 4 | 2 | 0 | 0 |  |

## 5. Pass or fail

On the main number the model needs an error at least 10 % lower than this room before, and a lower error than it in more than half of the homes, in test A **and** in test B.

| Test | Model | Role | Error | This room before | Limit | Homes better | Needed | Meets both |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| A | M1 adaptive curve | information only | 0.352 | 0.370 | 0.333 | 34 of 48 | 25 | no |
| A | M2 adaptive linear | chosen | 0.314 | 0.370 | 0.333 | 48 of 48 | 25 | yes |
| A | M3 boosted trees | information only | 0.318 | 0.370 | 0.333 | 46 of 48 | 25 | yes |
| B | M1 adaptive curve | information only | 0.384 | 0.420 | 0.378 | 10 of 11 | 6 | no |
| B | M2 adaptive linear | chosen | 0.396 | 0.420 | 0.378 | 8 of 11 | 6 | no |
| B | M3 boosted trees | information only | 0.509 | 0.420 | 0.378 | 2 of 11 | 6 | no |

The chosen model, M2 adaptive linear, **did not pass**: test A 0.314 °C (at most 0.333 °C) and better than this room before in 48 of 48 homes (needs 25); test B 0.396 °C (at most 0.378 °C) and better in 8 of 11 homes (needs 6).

## 6. How sure is the forecast

Each forecast comes with a range, the forecast plus and minus a width, that should hold the true temperature **8 times out of 10**. The width is learned from the errors on training homes that the model did not train on, for each distance ahead and number of earlier sessions (0, 1 to 2, 3 or more). A cell reads: share of the truth inside, then the width on each side in °C.

### Test A

| Distance | Group | M2 adaptive linear | This room before |
| --- | --- | --- | --- |
| +15 min | All | 80%, ±0.35 | 81%, ±0.39 |
| +15 min | 0 earlier | 81%, ±0.39 | 81%, ±0.38 |
| +15 min | 1-2 earlier | 80%, ±0.37 | 81%, ±0.40 |
| +15 min | 3+ earlier | 80%, ±0.34 | 82%, ±0.39 |
| +30 min | All | 80%, ±0.51 | 80%, ±0.56 |
| +30 min | 0 earlier | 81%, ±0.55 | 79%, ±0.57 |
| +30 min | 1-2 earlier | 81%, ±0.52 | 82%, ±0.58 |
| +30 min | 3+ earlier | 80%, ±0.50 | 80%, ±0.56 |
| +60 min | All | 81%, ±0.71 | 81%, ±0.80 |
| +60 min | 0 earlier | 80%, ±0.70 | 79%, ±0.75 |
| +60 min | 1-2 earlier | 80%, ±0.75 | 81%, ±0.83 |
| +60 min | 3+ earlier | 80%, ±0.71 | 81%, ±0.81 |

### Test B

| Distance | Group | M2 adaptive linear | This room before |
| --- | --- | --- | --- |
| +15 min | All | 73%, ±0.34 | 77%, ±0.40 |
| +15 min | 0 earlier | 64%, ±0.38 | 66%, ±0.36 |
| +15 min | 1-2 earlier | 67%, ±0.36 | 67%, ±0.40 |
| +15 min | 3+ earlier | 73%, ±0.34 | 78%, ±0.40 |
| +30 min | All | 73%, ±0.50 | 75%, ±0.57 |
| +30 min | 0 earlier | 64%, ±0.52 | 68%, ±0.58 |
| +30 min | 1-2 earlier | 68%, ±0.52 | 64%, ±0.60 |
| +30 min | 3+ earlier | 74%, ±0.50 | 76%, ±0.57 |
| +60 min | All | 78%, ±0.71 | 77%, ±0.80 |
| +60 min | 0 earlier | 60%, ±0.70 | 67%, ±0.75 |
| +60 min | 1-2 earlier | 84%, ±0.77 | 70%, ±0.80 |
| +60 min | 3+ earlier | 78%, ±0.71 | 78%, ±0.80 |

## 7. What a user notices

### Error at +30 minutes

A cell reads: how often the error is at most 0.5 °C / how often it is more than 1 °C.

#### Test A

| Moments | M2 adaptive linear | This room before | Average curve |
| --- | --- | --- | --- |
| All | 80% / 4% | 77% / 5% | 72% / 6% |
| 0 earlier | 77% / 3% | 75% / 4% | 75% / 4% |
| 1-2 earlier | 80% / 4% | 78% / 6% | 69% / 6% |
| 3+ earlier | 80% / 4% | 77% / 6% | 72% / 7% |
| 0-9 min | 74% / 5% | 68% / 6% | 50% / 12% |
| 10-24 min | 81% / 4% | 77% / 6% | 73% / 7% |
| 25-39 min | 81% / 3% | 79% / 5% | 76% / 4% |
| 40-60 min | 81% / 4% | 81% / 5% | 81% / 4% |

#### Test B

| Moments | M2 adaptive linear | This room before | Average curve |
| --- | --- | --- | --- |
| All | 73% / 8% | 71% / 10% | 68% / 13% |
| 0 earlier | 58% / 18% | 59% / 19% | 59% / 19% |
| 1-2 earlier | 68% / 16% | 61% / 21% | 53% / 16% |
| 3+ earlier | 74% / 7% | 72% / 9% | 69% / 13% |
| 0-9 min | 61% / 13% | 64% / 14% | 46% / 32% |
| 10-24 min | 73% / 7% | 71% / 9% | 64% / 15% |
| 25-39 min | 76% / 7% | 74% / 8% | 76% / 6% |
| 40-60 min | 78% / 7% | 74% / 10% | 78% / 7% |

### Minutes to the target

The predicted curve is read with straight lines between now and 15, 30 and 60 minutes, and compared with the first real reading at or below the target. **Middle error** and **within 10 min** use the moments where the room got there and a time was told. **Told and right** is the share of all moments where the room got there in which a time within 10 minutes was told. **Missed** says "not within 60 minutes" although the room got there; **false promise** tells a time although it did not. **Left out**: the session ended before we could know.

#### Test A, 1 °C below the temperature now

| Moments | Forecast | Cases | Room got there | Middle error (min) | Within 10 min | Told and right | Missed | False promise | Left out |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| All | M2 adaptive linear | 23,694 | 11,300 | 7.3 | 60% | 40% | 34% | 11% | 2,943 |
| All | This room before | 23,694 | 11,300 | 7.5 | 59% | 41% | 31% | 17% | 2,943 |
| All | Average curve | 23,694 | 11,300 | 13.0 | 48% | 23% | 50% | 4% | 2,943 |
| 0 earlier | M2 adaptive linear | 347 | 150 | 8.3 | 65% | 43% | 31% | 12% | 66 |
| 0 earlier | This room before | 347 | 150 | 13.2 | 44% | 26% | 42% | 7% | 66 |
| 0 earlier | Average curve | 347 | 150 | 13.2 | 44% | 26% | 42% | 7% | 66 |
| 1-2 earlier | M2 adaptive linear | 622 | 281 | 9.0 | 56% | 38% | 33% | 12% | 115 |
| 1-2 earlier | This room before | 622 | 281 | 7.1 | 57% | 41% | 30% | 17% | 115 |
| 1-2 earlier | Average curve | 622 | 281 | 13.0 | 47% | 27% | 40% | 4% | 115 |
| 3+ earlier | M2 adaptive linear | 22,725 | 10,869 | 6.8 | 62% | 42% | 33% | 12% | 2,762 |
| 3+ earlier | This room before | 22,725 | 10,869 | 7.5 | 61% | 43% | 31% | 18% | 2,762 |
| 3+ earlier | Average curve | 22,725 | 10,869 | 13.0 | 49% | 22% | 51% | 3% | 2,762 |
| 0-9 min | M2 adaptive linear | 5,403 | 4,997 | 6.1 | 66% | 62% | 7% | 80% | 31 |
| 0-9 min | This room before | 5,403 | 4,997 | 6.5 | 63% | 61% | 4% | 83% | 31 |
| 0-9 min | Average curve | 5,403 | 4,997 | 13.0 | 48% | 48% | 0% | 100% | 31 |
| 10-24 min | M2 adaptive linear | 5,003 | 3,007 | 10.2 | 49% | 32% | 36% | 31% | 431 |
| 10-24 min | This room before | 5,003 | 3,007 | 9.6 | 52% | 29% | 44% | 33% | 431 |
| 10-24 min | Average curve | 5,003 | 3,007 | no case | no case | 0% | 100% | 0% | 431 |
| 25-39 min | M2 adaptive linear | 4,661 | 1,615 | 10.0 | 50% | 9% | 80% | 11% | 773 |
| 25-39 min | This room before | 4,661 | 1,615 | 8.6 | 60% | 17% | 71% | 18% | 773 |
| 25-39 min | Average curve | 4,661 | 1,615 | no case | no case | 0% | 100% | 0% | 773 |
| 40-60 min | M2 adaptive linear | 8,627 | 1,681 | 12.5 | 43% | 2% | 95% | 2% | 1,708 |
| 40-60 min | This room before | 8,627 | 1,681 | 7.5 | 58% | 7% | 87% | 8% | 1,708 |
| 40-60 min | Average curve | 8,627 | 1,681 | no case | no case | 0% | 100% | 0% | 1,708 |

#### Test A, 2 °C below the temperature now

| Moments | Forecast | Cases | Room got there | Middle error (min) | Within 10 min | Told and right | Missed | False promise | Left out |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| All | M2 adaptive linear | 23,172 | 3,229 | 9.1 | 54% | 19% | 66% | 1% | 3,465 |
| All | This room before | 23,172 | 3,229 | 9.4 | 52% | 23% | 59% | 3% | 3,465 |
| All | Average curve | 23,172 | 3,229 | no case | no case | 0% | 100% | 0% | 3,465 |
| 0 earlier | M2 adaptive linear | 336 | 33 | 24.1 | 0% | 0% | 98% | 0% | 77 |
| 0 earlier | This room before | 336 | 33 | no case | no case | 0% | 100% | 0% | 77 |
| 0 earlier | Average curve | 336 | 33 | no case | no case | 0% | 100% | 0% | 77 |
| 1-2 earlier | M2 adaptive linear | 608 | 77 | 9.6 | 58% | 14% | 78% | 1% | 129 |
| 1-2 earlier | This room before | 608 | 77 | 6.4 | 66% | 31% | 54% | 6% | 129 |
| 1-2 earlier | Average curve | 608 | 77 | no case | no case | 0% | 100% | 0% | 129 |
| 3+ earlier | M2 adaptive linear | 22,228 | 3,119 | 8.3 | 56% | 20% | 65% | 2% | 3,259 |
| 3+ earlier | This room before | 22,228 | 3,119 | 9.3 | 53% | 23% | 58% | 4% | 3,259 |
| 3+ earlier | Average curve | 22,228 | 3,119 | no case | no case | 0% | 100% | 0% | 3,259 |
| 0-9 min | M2 adaptive linear | 5,196 | 2,357 | 8.9 | 54% | 25% | 57% | 15% | 238 |
| 0-9 min | This room before | 5,196 | 2,357 | 9.3 | 52% | 28% | 51% | 23% | 238 |
| 0-9 min | Average curve | 5,196 | 2,357 | no case | no case | 0% | 100% | 0% | 238 |
| 10-24 min | M2 adaptive linear | 4,815 | 581 | 10.8 | 41% | 1% | 97% | 1% | 619 |
| 10-24 min | This room before | 4,815 | 581 | 7.3 | 66% | 7% | 89% | 5% | 619 |
| 10-24 min | Average curve | 4,815 | 581 | no case | no case | 0% | 100% | 0% | 619 |
| 25-39 min | M2 adaptive linear | 4,590 | 178 | no case | no case | 0% | 100% | 0% | 844 |
| 25-39 min | This room before | 4,590 | 178 | 7.2 | 59% | 3% | 95% | 1% | 844 |
| 25-39 min | Average curve | 4,590 | 178 | no case | no case | 0% | 100% | 0% | 844 |
| 40-60 min | M2 adaptive linear | 8,571 | 113 | 3.1 | 50% | 0% | 100% | 0% | 1,764 |
| 40-60 min | This room before | 8,571 | 113 | 18.0 | 30% | 1% | 98% | 0% | 1,764 |
| 40-60 min | Average curve | 8,571 | 113 | no case | no case | 0% | 100% | 0% | 1,764 |

#### Test B, 1 °C below the temperature now

| Moments | Forecast | Cases | Room got there | Middle error (min) | Within 10 min | Told and right | Missed | False promise | Left out |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| All | M2 adaptive linear | 3,106 | 1,852 | 7.0 | 63% | 47% | 25% | 28% | 744 |
| All | This room before | 3,106 | 1,852 | 6.3 | 64% | 44% | 32% | 29% | 744 |
| All | Average curve | 3,106 | 1,852 | 12.5 | 38% | 20% | 49% | 5% | 744 |
| 0 earlier | M2 adaptive linear | 91 | 58 | 17.7 | 35% | 28% | 36% | 14% | 38 |
| 0 earlier | This room before | 91 | 58 | 12.0 | 48% | 38% | 36% | 7% | 38 |
| 0 earlier | Average curve | 91 | 58 | 12.0 | 48% | 38% | 36% | 7% | 38 |
| 1-2 earlier | M2 adaptive linear | 200 | 136 | 6.5 | 56% | 44% | 27% | 22% | 51 |
| 1-2 earlier | This room before | 200 | 136 | 4.1 | 65% | 44% | 37% | 28% | 51 |
| 1-2 earlier | Average curve | 200 | 136 | 14.0 | 40% | 22% | 46% | 4% | 51 |
| 3+ earlier | M2 adaptive linear | 2,815 | 1,658 | 7.0 | 64% | 49% | 23% | 29% | 655 |
| 3+ earlier | This room before | 2,815 | 1,658 | 6.1 | 65% | 46% | 30% | 30% | 655 |
| 3+ earlier | Average curve | 2,815 | 1,658 | 12.5 | 38% | 21% | 48% | 6% | 655 |
| 0-9 min | M2 adaptive linear | 623 | 599 | 4.2 | 75% | 75% | 0% | 98% | 37 |
| 0-9 min | This room before | 623 | 599 | 4.0 | 75% | 74% | 2% | 93% | 37 |
| 0-9 min | Average curve | 623 | 599 | 11.5 | 44% | 44% | 0% | 100% | 37 |
| 10-24 min | M2 adaptive linear | 850 | 619 | 9.0 | 57% | 46% | 20% | 67% | 140 |
| 10-24 min | This room before | 850 | 619 | 9.5 | 54% | 39% | 32% | 53% | 140 |
| 10-24 min | Average curve | 850 | 619 | 22.1 | 26% | 10% | 60% | 21% | 140 |
| 25-39 min | M2 adaptive linear | 745 | 355 | 9.8 | 51% | 17% | 64% | 26% | 234 |
| 25-39 min | This room before | 745 | 355 | 9.5 | 54% | 14% | 72% | 25% | 234 |
| 25-39 min | Average curve | 745 | 355 | no case | no case | 0% | 100% | 0% | 234 |
| 40-60 min | M2 adaptive linear | 888 | 279 | 15.6 | 19% | 4% | 83% | 14% | 333 |
| 40-60 min | This room before | 888 | 279 | 5.0 | 74% | 10% | 83% | 20% | 333 |
| 40-60 min | Average curve | 888 | 279 | no case | no case | 0% | 100% | 0% | 333 |

#### Test B, 2 °C below the temperature now

| Moments | Forecast | Cases | Room got there | Middle error (min) | Within 10 min | Told and right | Missed | False promise | Left out |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| All | M2 adaptive linear | 2,920 | 639 | 8.5 | 54% | 18% | 66% | 2% | 930 |
| All | This room before | 2,920 | 639 | 7.5 | 65% | 25% | 59% | 6% | 930 |
| All | Average curve | 2,920 | 639 | no case | no case | 0% | 100% | 0% | 930 |
| 0 earlier | M2 adaptive linear | 85 | 26 | no case | no case | 0% | 100% | 0% | 44 |
| 0 earlier | This room before | 85 | 26 | no case | no case | 0% | 100% | 0% | 44 |
| 0 earlier | Average curve | 85 | 26 | no case | no case | 0% | 100% | 0% | 44 |
| 1-2 earlier | M2 adaptive linear | 185 | 46 | 10.4 | 41% | 18% | 62% | 3% | 66 |
| 1-2 earlier | This room before | 185 | 46 | 7.0 | 76% | 34% | 57% | 17% | 66 |
| 1-2 earlier | Average curve | 185 | 46 | no case | no case | 0% | 100% | 0% | 66 |
| 3+ earlier | M2 adaptive linear | 2,650 | 567 | 8.3 | 55% | 19% | 64% | 2% | 820 |
| 3+ earlier | This room before | 2,650 | 567 | 7.6 | 61% | 24% | 56% | 6% | 820 |
| 3+ earlier | Average curve | 2,650 | 567 | no case | no case | 0% | 100% | 0% | 820 |
| 0-9 min | M2 adaptive linear | 586 | 331 | 7.5 | 56% | 28% | 50% | 33% | 74 |
| 0-9 min | This room before | 586 | 331 | 6.2 | 67% | 36% | 45% | 38% | 74 |
| 0-9 min | Average curve | 586 | 331 | no case | no case | 0% | 100% | 0% | 74 |
| 10-24 min | M2 adaptive linear | 777 | 188 | 9.6 | 58% | 7% | 86% | 4% | 213 |
| 10-24 min | This room before | 777 | 188 | 7.2 | 68% | 15% | 76% | 11% | 213 |
| 10-24 min | Average curve | 777 | 188 | no case | no case | 0% | 100% | 0% | 213 |
| 25-39 min | M2 adaptive linear | 700 | 68 | 16.2 | 0% | 0% | 99% | 0% | 279 |
| 25-39 min | This room before | 700 | 68 | 12.6 | 35% | 3% | 93% | 3% | 279 |
| 25-39 min | Average curve | 700 | 68 | no case | no case | 0% | 100% | 0% | 279 |
| 40-60 min | M2 adaptive linear | 857 | 52 | no case | no case | 0% | 100% | 0% | 364 |
| 40-60 min | This room before | 857 | 52 | 21.6 | 25% | 1% | 95% | 3% | 364 |
| 40-60 min | Average curve | 857 | 52 | no case | no case | 0% | 100% | 0% | 364 |

## 8. Sensor trouble

The test data as AURA's sensor might read it, without training again. The whole temperature series changes, including the earlier sessions of the room and the answers. Main number, for M2 adaptive linear and this room before.

| Trouble | Test | M2 adaptive linear | This room before | Limit | Homes better | Meets the rule |
| --- | --- | --- | --- | --- | --- | --- |
| None (as measured) | A | 0.314 | 0.370 | 0.333 | 48 of 48 | yes |
| None (as measured) | B | 0.396 | 0.420 | 0.378 | 8 of 11 | no |
| 3 °C too warm | A | 0.344 | 0.370 | 0.333 | 35 of 48 | no |
| 3 °C too warm | B | 0.424 | 0.420 | 0.378 | 5 of 11 | no |
| 3 °C too cold | A | 0.322 | 0.370 | 0.333 | 44 of 48 | yes |
| 3 °C too cold | B | 0.390 | 0.420 | 0.378 | 9 of 11 | no |
| Noise of 0.2 °C | A | 0.394 | 0.456 | 0.411 | 46 of 48 | yes |
| Noise of 0.2 °C | B | 0.465 | 0.511 | 0.460 | 10 of 11 | no |
| 3 °C too warm and noise | A | 0.413 | 0.456 | 0.411 | 42 of 48 | no |
| 3 °C too warm and noise | B | 0.487 | 0.511 | 0.460 | 7 of 11 | no |
| 3 °C too cold and noise | A | 0.401 | 0.456 | 0.411 | 45 of 48 | yes |
| 3 °C too cold and noise | B | 0.463 | 0.511 | 0.460 | 11 of 11 | no |

**With a 3 °C shift the chosen model fails the pass rule:** 3 °C too warm (test A), 3 °C too warm (test B), 3 °C too cold (test B). As measured, without any shift, it already fails test B.

## 9. All distances

Average error in °C. The distances are not measured on the same sessions (see the baseline report), and rows with different numbers of earlier sessions hold different moments.

### Test A by minutes since the start

| Distance | Group | No change | Same speed | Average curve | This room before | M1 adaptive curve | M2 adaptive linear | M3 boosted trees |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| +15 min | 0-9 | 0.96 | 0.78 | 0.41 | 0.31 | 0.29 | 0.27 | 0.29 |
| +15 min | 10-24 | 0.48 | 0.54 | 0.27 | 0.25 | 0.24 | 0.22 | 0.22 |
| +15 min | 25-39 | 0.32 | 0.31 | 0.22 | 0.23 | 0.21 | 0.20 | 0.19 |
| +15 min | 40-60 | 0.26 | 0.26 | 0.21 | 0.24 | 0.20 | 0.22 | 0.20 |
| +30 min | 0-9 | 1.40 | 1.08 | 0.57 | 0.41 | 0.41 | 0.36 | 0.36 |
| +30 min | 10-24 | 0.74 | 1.24 | 0.40 | 0.37 | 0.35 | 0.31 | 0.32 |
| +30 min | 25-39 | 0.51 | 0.64 | 0.35 | 0.35 | 0.32 | 0.31 | 0.30 |
| +30 min | 40-60 | 0.40 | 0.47 | 0.31 | 0.33 | 0.29 | 0.31 | 0.29 |
| +60 min | 0-9 | 1.79 | 1.43 | 0.72 | 0.55 | 0.54 | 0.45 | 0.46 |
| +60 min | 10-24 | 1.05 | 2.85 | 0.56 | 0.53 | 0.50 | 0.47 | 0.46 |
| +60 min | 25-39 | 0.75 | 1.42 | 0.52 | 0.50 | 0.46 | 0.45 | 0.47 |
| +60 min | 40-60 | 0.61 | 1.00 | 0.50 | 0.51 | 0.44 | 0.45 | 0.46 |

### Test A by earlier sessions of the room

| Distance | Group | No change | Same speed | Average curve | This room before | M1 adaptive curve | M2 adaptive linear | M3 boosted trees |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| +15 min | 0 | 0.44 | 0.44 | 0.25 | 0.25 | 0.25 | 0.26 | 0.26 |
| +15 min | 1-2 | 0.46 | 0.43 | 0.27 | 0.26 | 0.24 | 0.24 | 0.22 |
| +15 min | 3+ | 0.48 | 0.45 | 0.26 | 0.25 | 0.22 | 0.22 | 0.22 |
| +30 min | 0 | 0.65 | 0.76 | 0.35 | 0.35 | 0.35 | 0.35 | 0.36 |
| +30 min | 1-2 | 0.72 | 0.78 | 0.41 | 0.37 | 0.36 | 0.34 | 0.33 |
| +30 min | 3+ | 0.74 | 0.85 | 0.39 | 0.36 | 0.33 | 0.32 | 0.32 |
| +60 min | 0 | 0.87 | 1.41 | 0.48 | 0.48 | 0.48 | 0.45 | 0.47 |
| +60 min | 1-2 | 1.04 | 1.53 | 0.61 | 0.56 | 0.54 | 0.50 | 0.48 |
| +60 min | 3+ | 1.04 | 1.65 | 0.56 | 0.52 | 0.47 | 0.46 | 0.47 |

### Test B by minutes since the start

| Distance | Group | No change | Same speed | Average curve | This room before | M1 adaptive curve | M2 adaptive linear | M3 boosted trees |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| +15 min | 0-9 | 1.26 | 0.84 | 0.63 | 0.37 | 0.38 | 0.38 | 0.47 |
| +15 min | 10-24 | 0.61 | 0.96 | 0.33 | 0.30 | 0.27 | 0.27 | 0.35 |
| +15 min | 25-39 | 0.39 | 0.42 | 0.27 | 0.28 | 0.26 | 0.26 | 0.28 |
| +15 min | 40-60 | 0.31 | 0.34 | 0.25 | 0.29 | 0.25 | 0.26 | 0.26 |
| +30 min | 0-9 | 1.74 | 1.65 | 0.83 | 0.53 | 0.53 | 0.53 | 0.63 |
| +30 min | 10-24 | 0.91 | 2.16 | 0.48 | 0.42 | 0.38 | 0.40 | 0.51 |
| +30 min | 25-39 | 0.57 | 0.87 | 0.37 | 0.40 | 0.34 | 0.38 | 0.44 |
| +30 min | 40-60 | 0.50 | 0.60 | 0.38 | 0.43 | 0.36 | 0.37 | 0.39 |
| +60 min | 0-9 | 2.19 | 3.58 | 0.88 | 0.66 | 0.61 | 0.59 | 0.66 |
| +60 min | 10-24 | 1.27 | 4.75 | 0.60 | 0.58 | 0.49 | 0.49 | 0.60 |
| +60 min | 25-39 | 0.92 | 1.82 | 0.59 | 0.60 | 0.52 | 0.52 | 0.60 |
| +60 min | 40-60 | 0.81 | 1.06 | 0.58 | 0.61 | 0.51 | 0.50 | 0.59 |

### Test B by earlier sessions of the room

| Distance | Group | No change | Same speed | Average curve | This room before | M1 adaptive curve | M2 adaptive linear | M3 boosted trees |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| +15 min | 0 | 0.65 | 0.73 | 0.41 | 0.41 | 0.41 | 0.44 | 0.44 |
| +15 min | 1-2 | 0.67 | 0.68 | 0.41 | 0.39 | 0.35 | 0.34 | 0.37 |
| +15 min | 3+ | 0.57 | 0.60 | 0.34 | 0.29 | 0.27 | 0.28 | 0.32 |
| +30 min | 0 | 0.97 | 1.49 | 0.58 | 0.58 | 0.58 | 0.61 | 0.66 |
| +30 min | 1-2 | 0.99 | 1.37 | 0.58 | 0.54 | 0.53 | 0.49 | 0.53 |
| +30 min | 3+ | 0.85 | 1.26 | 0.48 | 0.43 | 0.38 | 0.40 | 0.47 |
| +60 min | 0 | 1.38 | 3.28 | 0.81 | 0.81 | 0.81 | 0.80 | 0.83 |
| +60 min | 1-2 | 1.39 | 2.92 | 0.69 | 0.68 | 0.60 | 0.44 | 0.61 |
| +60 min | 3+ | 1.21 | 2.68 | 0.64 | 0.60 | 0.51 | 0.52 | 0.60 |

## 10. Size of the trained weights

Trained on all Hanoi homes and saved as JSON in the `--out` folder, not in the repository. The dashboard limit is 300 KB.

| Weights | Size | Within 300 KB |
| --- | --- | --- |
| M1 adaptive curve | 0.9 KB | yes |
| M2 adaptive linear | 2.3 KB | yes |
| M3 boosted trees | 292.9 KB | yes |
| This room before | 0.4 KB | yes |

## 11. Charts

![Error by guess and model](charts/error_by_guess.svg)

![Error by number of earlier sessions](charts/error_by_earlier.svg)

![How often the range holds](charts/range_holds.svg)
