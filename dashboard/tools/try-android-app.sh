#!/usr/bin/env bash
# Installs the app on the emulator (or phone) that adb sees, and checks that the login page
# shows up in light and dark mode with a readable status bar, and that "back" leaves the app.
#   bash tools/try-android-app.sh <app.apk> <folder for the pictures>
set -euo pipefail

apk=$1
pictures=$2
app=io.github.mufidjk.aura
tools=$(dirname "$0")
mkdir -p "$pictures"

fail() {
  adb exec-out screencap -p > "$pictures/failed.png" || true
  adb logcat -d > "$pictures/logcat.txt" || true
  # Which window is in front, and the color of the icons that the app asked for.
  adb shell dumpsys window > "$pictures/windows.txt" || true
  grep -E "mCurrentFocus|AppearanceRegion|apr=" "$pictures/windows.txt" >&2 || true
  echo "FAILED: $1" >&2
  exit 1
}

# Repeats a check for a minute, because an emulator can be slow.
wait_for() {
  local name=$1
  shift
  for _ in $(seq 30); do
    if "$@"; then
      echo "ok: $name"
      return
    fi
    sleep 2
  done
  fail "$name"
}

# The page describes itself to Android for screen readers, and uiautomator reads that.
login_page_shows() {
  adb shell uiautomator dump /sdcard/screen.xml > /dev/null 2>&1 || return 1
  adb exec-out cat /sdcard/screen.xml | grep -q "Kata sandi AURA"
}
# Android draws the clock, so only the picture shows if it has the right color.
clock_is_readable() { adb exec-out screencap | node "$tools/status-bar-readable.ts"; }
app_in_front() { adb shell dumpsys activity activities | grep -E "ResumedActivity" | grep -q "$app"; }
app_not_in_front() { ! app_in_front; }

adb install -r "$apk"
for mode in light dark; do
  adb shell am force-stop "$app"
  adb shell cmd uimode night "$([ "$mode" = dark ] && echo yes || echo no)" > /dev/null
  adb shell am start -W -n "$app/.MainActivity" > /dev/null
  wait_for "the login page in $mode mode" login_page_shows
  wait_for "the clock is readable in $mode mode" clock_is_readable
  sleep 2
  adb exec-out screencap -p > "$pictures/login-$mode.png"
done

wait_for "the app is in front" app_in_front
adb shell input keyevent KEYCODE_BACK
wait_for "\"back\" on the first page leaves the app" app_not_in_front
