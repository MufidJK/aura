import { describe, expect, test } from 'vitest'
import { commandTopics, deviceTopics, isDeviceId, parseTopic } from './topics.ts'

describe('isDeviceId', () => {
  test.each(['aura-01', 'abc', 'a23456789012345678901234'])('accepts %s', (id) => {
    expect(isDeviceId(id)).toBe(true)
  })
  test.each([
    'ab',
    'a234567890123456789012345',
    '1aura',
    '-aura',
    'Aura-01',
    'aura_01',
    'aura/01',
    'aura+',
    'aura#',
    'aura-01\n',
    '',
  ])('refuses %j', (id) => {
    expect(isDeviceId(id)).toBe(false)
  })
})

test('deviceTopics lists the ten topics the device writes', () => {
  expect(deviceTopics('aura-01')).toEqual([
    'aura/aura-01/status',
    'aura/aura-01/telemetry',
    'aura/aura-01/state',
    'aura/aura-01/event',
    'aura/aura-01/cmd/result',
    'aura/aura-01/config/current',
    'aura/aura-01/radar/live',
    'aura/aura-01/radar/setup',
    'aura/aura-01/cooling',
    'aura/aura-01/update',
  ])
})

test('commandTopics lists the two topics the device reads', () => {
  expect(commandTopics('aura-01')).toEqual(['aura/aura-01/cmd', 'aura/aura-01/config'])
})

test('a bad device ID cannot become a topic', () => {
  expect(() => deviceTopics('+')).toThrow('device ID')
})

describe('parseTopic', () => {
  test.each([
    ['aura/aura-01/status', 'status'],
    ['aura/aura-01/cmd/result', 'cmd/result'],
    ['aura/aura-01/config/current', 'config/current'],
    ['aura/aura-01/radar/live', 'radar/live'],
    ['aura/aura-01/radar/setup', 'radar/setup'],
    ['aura/aura-01/cooling', 'cooling'],
    ['aura/aura-01/update', 'update'],
  ])('reads %s', (topic, kind) => {
    expect(parseTopic('aura-01', topic)).toBe(kind)
  })
  test.each([
    'aura/aura-02/status',
    'aura/aura-01/cmd',
    'aura/aura-01/config',
    'aura/aura-01/status/x',
    'aura/aura-01/',
    'aura/aura-01/radar',
    'aura/aura-01/toString',
    'x/aura/aura-01/status',
    '',
  ])('refuses %j', (topic) => {
    expect(parseTopic('aura-01', topic)).toBeNull()
  })
})
