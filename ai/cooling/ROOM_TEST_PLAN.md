# Cooling forecast: plan of the test in one room

Written before any data of a real room exists. The first part is the text of the task, word
for word. The second part says how the code reads it where the text leaves a choice.
Changing a rule after the first real reading would be choosing by the test.

The forecast is frozen ([forecast.json](forecast.json)). This test changes nothing in it.

## The text

`python -m cooling.room_test --data <folder> --out <folder>`, and
`ai/cooling/ROOM_TEST_PLAN.md` with this section as text.

- Take one reading every 5 minutes: the last real reading at or before that moment, at most
  2 minutes old. Then use the stage 1 session rules and the frozen `forecast(...)`.
- An AC start needs at least 30 minutes of known "off" before it. Unknown AC status is not
  "off".
- **Guesses compared on the same moments:** the shipped forecast, no change, the average
  curve, and M2 trained on Hanoi (information only).
- **Main number:** error at +30 minutes, 10 to 24 minutes after the start, only from the
  fourth session on. Each session counts the same.
- Report also: +15 and +60 minutes, how often the range holds, and the first 3 sessions
  alone.
- **Minutes to 1 °C below the temperature now**, measured on the 15-second readings, using
  the middle estimate without the silence rule: how often it is within 10 minutes, how
  often it was missed, and how often it was false.
- **When it counts:** at least 10 usable sessions, so at least 7 after the learning ones.
  With fewer, the report says "not enough data yet" at the top and gives the numbers without
  a conclusion.
- **What follows:** one room never changes `forecast.json` by itself. If the shipped
  forecast is worse than "no change", we do not show it to users. If M2 is at least 10 %
  better than the shipped forecast, or minutes are within 10 minutes at least 75 % of the
  time, the report says "worth discussing with the team". Nothing more.
- The report goes to `--out`, not into the repository. It has no name, no address, and no
  exact clock times.

## How the code reads it

**Readings.** A real reading has `temp_ok` true and a temperature. The time of a reading is
when the laptop received it; the clock of the device is not used. The moments every 5
minutes are on the clock (:00, :05, and so on).

**AC status** is on, off, or unknown. It comes from the device and from times by hand.

- It is unknown before the first word about it, and after more than 2 minutes without a
  reading, until the device or a time by hand says it again.
- What the broker only repeats after a new connection is not a change of the AC.
- A device that says "unknown" takes away what the device said before, not a time by hand.

**Times by hand win over the device:**

- A device change to the same status up to 10 minutes before a time by hand is the same
  event, and the time by hand counts.
- A device change to the other status within 2 minutes of a time by hand is ignored.
- After a gap, a state that the device only repeats does not overrule a time by hand given
  during the gap. If it contradicts a time by hand from before the gap, the status is
  unknown: nobody can tell which is right.

**Sessions** follow the stage 1 rules for 5-minute data: 30 minutes off before and 30
minutes on, an off gap of at most 15 minutes stays inside a session, a gap of at most 10
minutes in temperature or humidity is filled for finding sessions only, and a session keeps
at most 2 hours. The AC turned on at the first minute with the status on. The forecast is
asked at the moments of stage 2: the 5-minute readings from 0 to 60 minutes after that.

Stage 1 counts readings, and 6 readings of "off" can be only 26 minutes. So a start also
needs the status "off" at every one of the 30 minutes before the AC turned on.

**Which sessions count.**

- All sessions that the rules find are numbered in time order. The first 3 are the learning
  ones: the dashboard will show no number during them.
- A session is **usable** when it has a moment 10 to 24 minutes after the start with a
  measured temperature 30 minutes later, so it can add to the main number.
- The test counts with at least 10 usable sessions, of which at least 7 come after the
  first 3.

**Errors** are the average absolute error in °C inside each session, then over sessions.
+15 and +60 minutes are given for the same moments, 10 to 24 minutes after the start. "How
often the range holds" counts the same way.

**Guesses.** The shipped forecast is `forecast()` with the earlier sessions of this room.
The average curve is the one in `forecast.json`. M2 uses the weights that stage 4 learned
from all Hanoi homes (`ai/cooling/out/model/weights_M2.json`); without that file, the report
says that M2 was not compared.

**Minutes** are asked at the moments from 10 to 60 minutes after the start, from the fourth
session on. The dashboard shows nothing in the first 10 minutes.

- The estimate reads the middle curve of the shipped forecast, with straight lines between
  now and 15, 30, and 60 minutes, and no rule that keeps it silent.
- The truth is the first 15-second reading at or below the target, within 60 minutes and
  before the session ends. When the session ends first, the truth is not known and the
  moment is left out.
- **Within 10 minutes:** of the times given, the share that is at most 10 minutes from the
  truth. A time for a target that was never reached is not within 10 minutes.
- **Missed:** of the moments where the target was reached, the share with no time.
- **False:** of the moments where it was never reached, the share with a time.
- Each session counts the same.

**What follows.** "Worse than no change" means a strictly larger main number. "At least 10 %
better" means that the error of M2 is at most 90 % of the error of the shipped forecast.
"Within 10 minutes at least 75 % of the time" is the share of the times given.
