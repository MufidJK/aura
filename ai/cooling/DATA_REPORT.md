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

| Home | Bedroom | Living room |
| --- | --- | --- |
| HN-AP01 | 1 | 0 |
| HN-AP02 | 105 | 20 |
| HN-AP03 | 1 | 0 |
| HN-AP04 | 19 | 18 |
| HN-AP05 | 0 | 2 |
| HN-AP06 | 14 | 29 |
| HN-AP07 | 153 | 2 |
| HN-AP08 | 1 | 9 |
| HN-AP09 | 1 | 21 |
| HN-AP10 | 42 | 1 |
| HN-AP11 | 143 | 0 |
| HN-AP12 | 98 | 31 |
| HN-AP13 | 84 | 3 |
| HN-AP14 | 54 | 7 |
| HN-AP15 | 63 | 34 |
| HN-AP16 | 35 | 36 |
| HN-AP17 | 158 | 53 |
| HN-AP18 | 137 | 1 |
| HN-AP19 | 222 | 0 |
| HN-AP20 | 0 | 2 |
| HN-AP21 | 40 | 55 |
| HN-AP22 | 86 | 34 |
| HN-AP23 | 140 | 1 |
| HN-AP24 | 61 | 3 |
| HN-AP25 | 140 | 62 |
| HN-AP26 | 181 | 36 |
| HN-AP27 | 72 | 6 |
| HN-AP28 | 237 | 11 |
| HN-AP29 | 29 | 8 |
| HN-AP30 | 0 | 23 |
| HN-AP31 | 32 | 57 |
| HN-AP32 | 112 | 4 |
| HN-AP33 | 100 | 115 |
| HN-AP34 | 119 | 26 |
| HN-AP35 | 219 | 82 |
| HN-AP36 | 110 | 25 |
| HN-AP37 | 82 | 8 |
| HN-AP38 | 204 | 80 |
| HN-AP39 | 0 | 0 |
| HN-AP40 | 152 | 47 |
| HN-AP41 | no sensor | 131 |
| HN-AP42 | no sensor | 85 |
| HN-AP43 | 38 | 53 |
| HN-AP44 | 114 | 51 |
| HN-AP45 | 119 | 13 |
| HN-AP46 | 0 | 11 |
| HN-AP47 | 122 | 85 |
| HN-AP48 | 172 | 40 |
| HN-AP49 | 0 | 1 |
| HY-01 | 23 | no sensor |
| HY-02 | 35 | no sensor |
| HY-03 | 24 | no sensor |
| HY-04 | 31 | no sensor |
| HY-05 | 49 | no sensor |
| HY-06 | 47 | no sensor |
| HY-07 | 18 | no sensor |
| HY-08 | 32 | no sensor |
| HY-09 | 23 | no sensor |
| HY-10 | 24 | no sensor |
| HY-11 | 24 | no sensor |

## 4. Start temperature and drop

|  | Hanoi | Hyderabad |
| --- | --- | --- |
| Start temperature (°C) | 31.10 (n=5434) | 33.00 (n=330) |
| Drop after 15 min (°C) | 0.90 (n=5434) | 1.40 (n=330) |
| Drop after 30 min (°C) | 1.40 (n=5434) | 1.80 (n=330) |
| Drop after 60 min (°C) | 1.70 (n=5055) | 2.20 (n=272) |
| Change in the last step before the start (°C) | mean -0.19, median -0.10 (n=5434) | mean -0.76, median -0.60 (n=330) |

Medians. A positive drop means the room got cooler. The last row shows how much of the cooling is already over at the first "on" reading: a negative value means `temp_start` is lower than the temperature one step earlier.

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

## 7. Source files

| Dataset | File | SHA-256 |
| --- | --- | --- |
| Hanoi | `15-minute measurement datasets from 49 residential apartments in hot and humid climates for hygrothermal building simulation and occupant behavior studies.zip` | `dc59b31a67c54a530a35b2f8fb940c662fa4bc83e9cafb96c9f97c3b1867d928` |
| Hyderabad | `reside.zip` | `ae841ec127b84063078c1f6cf9e980583338c2eb3351cc8f0a1a13b4edbf56d6` |
| Philippines (locked final exam) | `filipina-ac.zip` | `80f0984d5350bd6f5544ad5b881c710d49b197ef5c31eb762df7ee25af20a147` |

The Philippine file matches the expected SHA-256. It was not extracted, listed or read; its bytes were only hashed.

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
