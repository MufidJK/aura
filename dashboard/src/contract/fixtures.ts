/** Example messages from SCHEMA v0.2, for tests only. */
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
