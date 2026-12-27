"""From the files of the recorder to readings and an AC status. All rooms are made up."""

from datetime import timezone

import numpy as np
import pandas as pd
import pytest

from cooling.room_data import ac_timeline, read_records, status_at, tables

from made_up_room import START, ac, hand, link, reading, room, stamp, write

ON, OFF, UNKNOWN = 1.0, 0.0, None


def moment(minute):
    utc = START.astimezone(timezone.utc).replace(tzinfo=None)
    return pd.Timestamp(utc) + pd.Timedelta(minutes=minute)


def status(records, *minutes, tmp_path=None, to=None):
    """The AC status at these minutes, with a reading every minute unless some are given."""
    if not any(r["kind"] == "reading" for r in records):
        records = records + [reading(m) for m in range(to or int(max(minutes)) + 1)]
    write(tmp_path, records)
    timeline = ac_timeline(read_records(tmp_path)[0])
    values = [status_at(timeline, moment(m)) for m in minutes]
    return [UNKNOWN if np.isnan(v) else v for v in values]


def test_unknown_until_somebody_says_it(tmp_path):
    assert status([ac(10, "off")], 5, 10, 20, tmp_path=tmp_path) == [UNKNOWN, OFF, OFF]


def test_a_device_change_counts_from_its_moment(tmp_path):
    records = [ac(0, "off", snapshot=True), ac(10, "on"), ac(20, "off")]
    assert status(records, 9, 10, 19, 20, tmp_path=tmp_path) == [OFF, ON, ON, OFF]


def test_what_the_device_does_not_know_is_not_off(tmp_path):
    records = [ac(0, "unknown", None, snapshot=True), ac(10, "on")]
    assert status(records, 5, 10, tmp_path=tmp_path) == [UNKNOWN, ON]


def test_more_than_2_minutes_without_a_reading_makes_it_unknown(tmp_path):
    readings = [reading(m) for m in (0, 1, 2, 5, 6)]
    records = [ac(0, "off", snapshot=True), *readings]
    assert status(records, 2, 4, 4.5, 6, tmp_path=tmp_path) == [OFF, OFF, UNKNOWN, UNKNOWN]


def test_the_device_says_it_again_after_a_gap(tmp_path):
    readings = [reading(m) for m in (0, 1, 20, 21)]
    records = [ac(0, "off", snapshot=True), ac(20, "off", snapshot=True), *readings]
    assert status(records, 1, 10, 20, 21, tmp_path=tmp_path) == [OFF, UNKNOWN, OFF, OFF]


class TestByHand:
    def test_wins_over_what_the_device_keeps_saying(self, tmp_path):
        records = [ac(0, "off", snapshot=True), hand(10, "on"), ac(15, "off", snapshot=True)]
        assert status(records, 9, 10, 15, 16, tmp_path=tmp_path) == [OFF, ON, ON, ON]

    def test_a_later_change_of_the_device_counts_again(self, tmp_path):
        records = [ac(0, "off", "button", snapshot=True), hand(10, "on"), ac(60, "off", "app")]
        assert status(records, 59, 60, tmp_path=tmp_path) == [ON, OFF]

    def test_its_time_counts_when_the_device_noticed_the_same_a_bit_earlier(self, tmp_path):
        records = [ac(0, "off", snapshot=True), ac(12, "on"), hand(20, "on")]
        assert status(records, 12, 19, 20, tmp_path=tmp_path) == [OFF, OFF, ON]

    def test_but_not_more_than_10_minutes_earlier(self, tmp_path):
        records = [ac(0, "off", snapshot=True), ac(9, "on"), hand(20, "on")]
        assert status(records, 9, 20, tmp_path=tmp_path) == [ON, ON]

    def test_wins_when_the_device_says_the_opposite_at_the_same_moment(self, tmp_path):
        before = [ac(0, "off", snapshot=True), ac(19, "on"), hand(20, "off")]
        after = [ac(0, "off", snapshot=True), hand(20, "on"), ac(22, "off", "button")]
        assert status(before, 19, 20, 25, tmp_path=tmp_path / "a") == [OFF, OFF, OFF]
        assert status(after, 22, 25, tmp_path=tmp_path / "b") == [ON, ON]

    def test_a_given_off_holds_when_the_device_forgets(self, tmp_path):
        records = [ac(0, "on", snapshot=True), hand(10, "off"), ac(15, "unknown", None)]
        assert status(records, 10, 20, tmp_path=tmp_path) == [OFF, OFF]

    def test_given_during_a_gap_it_beats_what_the_device_repeats(self, tmp_path):
        readings = [reading(m) for m in (0, 1, 20, 21)]
        records = [ac(0, "off", snapshot=True), hand(10, "on"), ac(20, "off", snapshot=True), *readings]
        assert status(records, 20, 21, tmp_path=tmp_path) == [ON, ON]

    def test_from_before_a_gap_and_contradicted_it_is_unknown(self, tmp_path):
        readings = [reading(m) for m in (0, 1, 20, 21)]
        records = [ac(0, "off", snapshot=True), hand(1, "on"), ac(20, "off", snapshot=True), *readings]
        assert status(records, 1, 20, 21, tmp_path=tmp_path) == [ON, UNKNOWN, UNKNOWN]


class TestFiles:
    def test_all_days_in_time_order_with_broken_lines_counted(self, tmp_path):
        write(tmp_path, [reading(24 * 60), reading(0)])
        first = sorted(tmp_path.iterdir())[0]
        with first.open("a", encoding="utf-8") as file:
            file.write('{"at":"2026-01-05T18:0\n\n{"kind":"reading"}\n[1]\n')
        records, broken = read_records(tmp_path)
        assert [r["at"] for r in records] == [moment(0), moment(24 * 60)]
        assert broken == 3

    def test_a_folder_without_a_recording_is_refused(self, tmp_path):
        with pytest.raises(FileNotFoundError, match="room-"):
            read_records(tmp_path)


class TestTables:
    def build(self, tmp_path, records):
        write(tmp_path, records)
        return tables(read_records(tmp_path)[0])

    def test_one_reading_every_5_minutes_the_last_one_at_most_2_minutes_old(self, tmp_path):
        readings = [reading(0.5, 29.0), reading(3, 28.0), reading(5, 27.0), reading(5.25, 26.0),
                    reading(8, 25.0), reading(14.5, 24.0), reading(15.5, 23.0)]  # fmt: skip
        data = self.build(tmp_path, readings)
        assert list(data.table["time"]) == [moment(5), moment(10), moment(15)]
        temps = data.table["temp_c"]
        assert temps.iloc[0] == 27.0  # the one of that moment, not the later one
        assert temps.iloc[1] == 25.0  # 2 minutes old
        assert temps.iloc[2] == 24.0

    def test_a_reading_of_a_broken_sensor_is_not_a_real_reading(self, tmp_path):
        readings = [reading(0, 29.0), reading(4, 28.0), reading(4.5, None, ok=False), reading(5, 12.0, ok=False)]
        data = self.build(tmp_path, readings)
        assert list(data.table["temp_c"]) == [29.0, 28.0]
        assert list(data.fine["temp_c"]) == [29.0, 28.0]

    def test_the_clock_of_the_device_plays_no_part(self, tmp_path):
        records = room([0.05])
        wild = [r | {"ts": 1000 + (i % 7) * 10**9} if r["kind"] == "reading" else r for i, r in enumerate(records)]
        first = self.build(tmp_path / "a", records)
        second = self.build(tmp_path / "b", wild)
        pd.testing.assert_frame_equal(first.table, second.table)
        pd.testing.assert_frame_equal(first.sessions, second.sessions)

    def test_a_session_by_the_stage_1_rules(self, tmp_path):
        data = self.build(tmp_path, room([0.05]))
        session = data.sessions.iloc[0]
        assert len(data.sessions) == 1
        assert session["on_time"] == moment(60)
        assert session["minutes_on"] == 85
        assert session["temp_before"] == 30.0

    def test_an_off_that_is_too_short_to_count_is_told(self, tmp_path):
        changes = [ac(0, "on", snapshot=True), ac(10, "off"), ac(30, "on")]
        data = self.build(tmp_path, changes + [reading(m) for m in range(90)])
        assert len(data.sessions) == 0
        # The first: nobody knows the time before the recording.
        assert data.left_out == {"off_before_unknown": 1, "off_before_too_short": 1}

    def test_breaks_times_by_hand_and_days_are_counted(self, tmp_path):
        records = [link(0, True), hand(1, "off"), *[reading(m) for m in (0, 1, 30, 31)]]
        data = self.build(tmp_path, records)
        assert (data.breaks, data.by_hand, data.days, data.readings) == (1, 1, 1, 4)
        assert stamp(0).startswith("2026-01-05")
