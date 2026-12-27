# Cooling forecast: data report (stage 1)

Written by `python -m cooling.prepare`. Do not edit by hand. Summary numbers only:
the data files stay outside the repository.

## 1. Datasets

| Dataset | Homes | Rooms | First day | Last day | Rows | Step | No temperature | No humidity | AC unknown |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Hanoi | 49 | 96 | 2020-05-30 | 2021-06-14 | 3,363,840 | 15 min | 0.26% | 0.26% | 0.26% |
| Hyderabad | 11 | 11 | 2019-05-10 | 2019-05-28 | 60,192 | 5 min | 0.00% | 0.00% | 0.00% |

## 2. What was removed or changed

| Rule | Hanoi | Hyderabad |
| --- | --- | --- |
| Exact duplicate rows removed | 0 | 0 |
| Times with two rows that differ (mean used) | 0 | 3 |
| Temperature outside 10 to 45 °C (made missing) | 0 | 0 |
| Humidity outside 1 to 100 % (made missing) | 0 | 0 |
| Empty rows added for time steps with no reading | 0 | 3 |
| Temperature values filled (gap of at most 10 min) | 0 | 3 |
| Humidity values filled (gap of at most 10 min) | 0 | 3 |
| Temperature values left missing | 8,793 | 0 |
| Humidity values left missing | 8,793 | 0 |
| AC status made unknown: computed from climate, but no climate | 8,793 | 0 |
| Rows with unknown AC status | 8,793 | 0 |

- A gap is the number of missing readings times the step. One missing 15-minute reading is already longer than the limit, so nothing is filled in 15-minute data.
- `ac_on` is never filled. In Hyderabad it is read from the 1-minute log at the same minute as the temperature reading.
- Hanoi's `Year` to `Minute` columns disagree with `Data_Acquisition_Time` in 1,848,576 rows. Only the full timestamp is used.

## 3. Sessions

A session starts at the first "on" reading after at least 30 minutes of known "off". It
needs at least 30 minutes of AC on, keeps at most 2 hours, and ends at unknown AC status
or missing temperature or humidity. "Minutes on" runs from the first to the last reading
with the AC on, and a drop is read only inside that span: by the first "off" reading the
room has often started to warm again. So a session needs 7 readings at a 5-minute step,
or 3 at a 15-minute step.

| Dataset | Sessions | Homes with a session | Rooms with a session | Rooms never on |
| --- | --- | --- | --- | --- |
| Hanoi | 5434 | 48 | 85 | 11 |
| Hyderabad | 330 | 11 | 11 | 0 |

| Starts left out | Hanoi | Hyderabad |
| --- | --- | --- |
| Time before the start is not known (data start, gap) | 0 | 10 |
| AC was off for less than 30 minutes before | 0 | 16 |
| No temperature or humidity at the start | 0 | 0 |
| Less than 30 minutes of AC on with usable readings | 58 | 48 |

| Dataset | Off gap kept inside a session | Shortest off gap | Gaps of one reading |
| --- | --- | --- | --- |
| Hanoi | none | 120 min | 0 |
| Hyderabad | 15 min | 5 min | 12 |

**15-minute data.** One "off" reading counts as 15 minutes, but the AC may have been off
for anything up to almost 30, and shorter cycling cannot be seen at all. For Hanoi the
rule is therefore: **any "off" reading ends the session**. The published Hanoi labels have
no short off gaps, so this choice changes no session there.

**Cross-check.** Another analysis with almost the same rules found 344 sessions in the 11 Hyderabad bedrooms. This run finds 330 (-4.1%). Part of the difference comes from asking for 30 minutes between the first and the last "on" reading (7 readings, not 6).

### Sessions per room

| Dataset | Fewest | Middle room | Most |
| --- | --- | --- | --- |
| Hanoi | 0 | 35.5 | 237 |
| Hyderabad | 18 | 24 | 49 |

## 4. Start temperature and drop

|  | Hanoi | Hyderabad |
| --- | --- | --- |
| Start temperature (°C) | 31.10 (n=5434) | 33.00 (n=330) |
| Drop after 15 min (°C) | 0.90 (n=5434) | 1.40 (n=330) |
| Drop after 30 min (°C) | 1.40 (n=5434) | 1.80 (n=330) |
| Drop after 60 min (°C) | 1.70 (n=5055) | 2.20 (n=272) |
| Change in the last step before the start (°C) | mean -0.19, median -0.10 (n=5434) | mean -0.76, median -0.60 (n=330) |
| Temperature before the AC turned on, `temp_before` (°C) | 31.30 (n=5434) | 33.80 (n=330) |
| First "on" reading minus `temp_before` (°C) | -0.10 (n=5434) | -0.60 (n=330) |
| First "on" reading after `on_time` (min) | 0 (n=5434) | 2 (n=330) |

Medians. A positive drop means the room got cooler. "Change in the last step" shows how much of the cooling is already over at the first "on" reading: a negative value means `temp_start` is lower than the temperature one step earlier. The drops above are counted from `temp_start`; the last three rows describe the moment the AC turned on.

## 5. Sessions that do not cool

|  | Hanoi | Hyderabad |
| --- | --- | --- |
| Never below the start temperature | 0 of 5434 (0.0%) | 0 of 330 (0.0%) |
| Not below the start temperature after 30 minutes | 11 of 5434 (0.2%) | 2 of 330 (0.6%) |

All of them stay in `sessions.csv`; the first row is the `does_not_cool` mark. It is strict: one reading 0.1 °C below the start already counts as cooling. Read section 6 before using these numbers.

## 6. How the AC status was made

The status in both datasets is a **derived label, not a remote-control log**. In both,
room temperature helped to make it, so it is not independent of what we want to predict.

**Hanoi.** The dataset authors (Wang et al.) computed `AC_State` from the indoor climate.
Their [article on the data](https://doi.org/10.3390/app15094741) cites a
[2022 method](https://proceedings.open.tudelft.nl/clima2022/article/view/419): the AC counts as on while
temperature and absolute humidity are both far below the room's recent daily maxima, the
on and off moments are placed at local extremes of the two, and a check removes short
on/off changes. The 2022 paper reports F1 scores of 0.82 to 0.90 on four rooms, against
labels that people read from the same climate curves. The paper does not say which
settings made the published column.

**Hyderabad.** The RESIDE-AC authors (Tejaswini et al.) tagged `AC Status`
[by hand](https://doi.org/10.1186/s42162-022-00225-4) from the measured electric current.
They checked an "on" against a temperature drop 5 minutes later, and marked "off" when
the current fell and the temperature rose for 15 minutes.

What this means for our results:

- An "AC on" that does not cool is rare or removed by construction, above all in Hanoi.
  The share of sessions that do not cool is **not** how often a real AC fails to cool.
- In Hanoi the start was placed with the later temperature curve in view. AURA knows only
  the moment it sends the IR command, so results on Hanoi will look better than real use.
- A model can partly learn the labelling rule instead of the room.

**Limits that every report repeats.**

- The numbers can look better than real use. Both AC labels were made with help from room
  temperature, so the moment the AC turned on was chosen by people or programs that knew
  what the temperature did next.
- A model built on this data cannot tell whether an AC is broken: an "AC on" that does not
  cool is rare or removed by construction.
- In Hanoi the start is the first "on" reading, so the true start can be up to 15 minutes
  earlier. In Hyderabad it is the exact minute in the 1-minute AC record.

## 7. Source files

| Dataset | File | SHA-256 |
| --- | --- | --- |
| Hanoi | `15-minute measurement datasets from 49 residential apartments in hot and humid climates for hygrothermal building simulation and occupant behavior studies.zip` | `dc59b31a67c54a530a35b2f8fb940c662fa4bc83e9cafb96c9f97c3b1867d928` |
| Hyderabad | `reside.zip` | `ae841ec127b84063078c1f6cf9e980583338c2eb3351cc8f0a1a13b4edbf56d6` |
| Philippines (locked final exam) | `filipina-ac.zip` | `80f0984d5350bd6f5544ad5b881c710d49b197ef5c31eb762df7ee25af20a147` |

The Philippine file matches the expected SHA-256. The data stages do not extract, list or read it; they only hash its bytes. Only the final exam reads it ([EXAM_REPORT.md](EXAM_REPORT.md)).

Its rooms are classrooms and offices, not bedrooms. Before this work, the column names and
value ranges of 3 rooms were read to check the zip, and an early trial, separate from this
code, trained and tested other models on this dataset (random forest at +30 minutes:
1.08 °C, average curve: 1.31 °C). It is still a useful final exam, because no choice in this
code is made with it, but it is not a completely unseen one.

## 8. Temperature curves, looked at by hand

A note written by hand by the AI agent that wrote stage 1. The script repeats it and does
not recompute it, so it describes the files in section 7 and the rules above. For each
dataset it looked at plots of 12 sessions, from 1 hour before the start to 2.5 hours
after: 8 picked at random from different rooms, and 4 with the smallest 30-minute drop.

**Hanoi.** The 8 random sessions look like a cooling room: a clear fall of temperature
and humidity at the start. In 2 of them the temperature climbs again during the last
readings still labelled "on". The 4 weakest do not look convincing: one stays flat for two
hours, one had already cooled before the labelled start, one gets warmer for 45 minutes
first, and one dips briefly and comes back.

**Hyderabad.** The 8 random sessions look like a cooling room. In several the fall starts
5 to 10 minutes before the first "on" reading. The 4 weakest are real cooling that is
interrupted: the room warms again within the first 30 minutes, in places by several
degrees during an off gap that the 15-minute rule keeps inside the session.
