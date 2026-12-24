#include "radar_live_session.h"

#include "net_config.h"

bool RadarLiveSession::request(uint32_t nowMs) {
  const bool started = !running(nowMs);
  if (started) {
    active_ = true;
    firstMessageDue_ = true;
    gridMs_ = nowMs;
  }
  requestedMs_ = nowMs;
  return started;
}

bool RadarLiveSession::update(uint32_t nowMs) {
  if (!active_ || running(nowMs)) return false;
  active_ = false;
  return true;
}

bool RadarLiveSession::running(uint32_t nowMs) const {
  // A subtraction of unsigned numbers is right across the millis() wrap.
  return active_ && nowMs - requestedMs_ < kRadarLiveSessionMs;
}

bool RadarLiveSession::takeMessageDue(uint32_t nowMs) {
  if (!running(nowMs)) return false;
  const uint32_t sinceGridMs = nowMs - gridMs_;
  if (!firstMessageDue_ && sinceGridMs < kRadarLiveIntervalMs) return false;
  firstMessageDue_ = false;
  // To the last grid point that has passed: whole intervals only, so the grid stays.
  gridMs_ += sinceGridMs - sinceGridMs % kRadarLiveIntervalMs;
  return true;
}

uint32_t RadarLiveSession::secondsLeft(uint32_t nowMs) const {
  if (!running(nowMs)) return 0;
  const uint32_t leftMs = kRadarLiveSessionMs - (nowMs - requestedMs_);
  return (leftMs + 999) / 1000;
}
