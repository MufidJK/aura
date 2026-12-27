/** Example messages from SCHEMA v0.5, for tests only. */
export const online = { v: 1, online: true, fw: '0.1.0', ts: 1798790400 }
export const offline = { v: 1, online: false }
export const telemetry = {
  v: 1,
  ts: 1798790400,
  temp_c: 29.5,
  humidity_pct: 78,
  temp_sensor: 'dht22',
  temp_ok: true,
  lux: 120,
  lux_ok: true,
  outlet_temp_c: null,
  outlet_ok: false,
  presence: 'occupied',
  radar: { target: 'still', moving_cm: null, still_cm: 180, ok: true },
}
export const state = {
  v: 1,
  ts: 1798790400,
  ac: {
    power: 'on',
    mode: null,
    setpoint_c: null,
    fan: null,
    source: 'button',
    confirmed: false,
  },
  compressor_wait_s: 0,
  automation: { empty_off: true, empty_timeout_s: 900 },
  quiet_mode: false,
}
export const autoOff = { v: 1, ts: 1798790400, type: 'auto_off', detail: { empty_for_s: 900 } }
export const refusedResult = {
  v: 1,
  id: 'c-7f3a',
  ok: false,
  reason: 'compressor_wait',
  retry_after_s: 95,
}
export const okResult = { v: 1, id: 'c-7f3b', ok: true }
export const currentConfig = {
  v: 1,
  empty_off: true,
  empty_timeout_s: 900,
  quiet_mode: false,
  ignored: ['schedules'],
}
export const radarLive = {
  v: 1,
  ts: 1798790400,
  ok: true,
  target: 'still',
  moving_cm: null,
  still_cm: 180,
  move_energy: [12, 9, 14, 8, 6, 5, 3, 2, 2],
  still_energy: [0, 0, 72, 65, 20, 11, 8, 6, 5],
  lux: 120,
  lux_ok: true,
}
/** The radar gives nothing. The light sensor still works. */
export const radarLiveError = {
  ...radarLive,
  ok: false,
  target: null,
  still_cm: null,
  move_energy: null,
  still_energy: null,
}
export const radarSetup = {
  v: 1,
  ok: true,
  max_move_zone: 8,
  max_still_zone: 8,
  move_limits: [50, 50, 40, 30, 20, 15, 15, 15, 15],
  still_limits: [0, 0, 40, 40, 30, 30, 20, 20, 20],
  unoccupied_s: 5,
}
/** The radar did not answer when the device started. */
export const radarSetupUnknown = {
  v: 1,
  ok: false,
  max_move_zone: null,
  max_still_zone: null,
  move_limits: null,
  still_limits: null,
  unoccupied_s: null,
}
/** The same message as in the firmware test `test_cooling_is_the_schema_example`. */
export const cooling = {
  v: 1,
  on_ts: 1798790400,
  step_min: 5,
  sessions: [
    [31.6, 31.3, 31, 30.7, 30.4, 30.1, 29.8, 29.5, 29.2, 28.9, 28.6, 28.3, 28, 27.7, 27.4, 27.1, 26.8, 26.5, 26.2],
    [31.6, 31.3, 31, 30.7, 30.4, 30.1, 29.8],
    [31.6, 31.3, null, 30.7, 30.4, 30.1, 29.8],
  ],
}
/** A new device: no session yet, and none is running. */
export const coolingNew = { v: 1, on_ts: null, step_min: 5, sessions: [] }
export const updateIdle = { v: 1, state: 'idle', last: null }
export const updateInstalled = { v: 1, state: 'idle', last: { version: '0.3.0', ok: true } }
export const updateFailed = { v: 1, state: 'idle', last: { version: '0.3.0', ok: false, reason: 'crash' } }
export const updateDownloading = { v: 1, state: 'downloading', version: '0.3.0', progress_pct: 40 }
export const updateRestarting = { v: 1, state: 'restarting', version: '0.3.0' }
export const updateTrial = { v: 1, state: 'trial', version: '0.3.0' }
