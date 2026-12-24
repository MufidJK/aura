import { expect, test } from 'vitest'
import { radarState, type RadarSituation } from './state.ts'
import type { RadarFrame } from './types.ts'

const zones = [5, 5, 5, 5, 5, 5, 5, 5, 5]
const frame: RadarFrame = {
  at: 1000,
  ok: true,
  distanceCm: 180,
  moving: false,
  still: true,
  moveEnergy: zones,
  stillEnergy: zones,
  lux: 120,
}
const error: RadarFrame = { ...frame, ok: false, distanceCm: null, still: false, moveEnergy: null, stillEnergy: null }
const good: RadarSituation = { connected: true, online: true, refused: false, setupMissing: false, frame, fresh: true }

test.each<[string, Partial<RadarSituation>, ReturnType<typeof radarState>]>([
  ['all is well', {}, 'live'],
  ['no connection', { connected: false }, 'unreachable'],
  ['device offline', { online: false }, 'unreachable'],
  ['no radar/setup for 5 s', { setupMissing: true, frame: undefined, fresh: false }, 'old_firmware'],
  ['refused', { refused: true, frame: undefined, fresh: false }, 'old_firmware'],
  ['nobody knows yet whether the device is online', { online: null, setupMissing: true, fresh: false }, 'waiting'],
  ['no frame yet', { frame: undefined, fresh: false }, 'waiting'],
  ['no frame for 5 s', { fresh: false }, 'waiting'],
  ['the radar gives nothing', { frame: error }, 'radar_error'],
  ['good, but without energies', { frame: { ...frame, moveEnergy: null, stillEnergy: null } }, 'no_energies'],
  // The first one that fits.
  ['offline and refused', { online: false, refused: true }, 'unreachable'],
  ['refused with an old error', { refused: true, frame: error, fresh: false }, 'old_firmware'],
  ['an old error', { frame: error, fresh: false }, 'waiting'],
])('%s', (_name, change, state) => {
  expect(radarState({ ...good, ...change })).toBe(state)
})
