import { describe, expect, test } from 'vitest'
import { resolveBrokerUrl } from './broker-url.ts'

const http = (hostname: string) => ({ protocol: 'http:', hostname })
const https = (hostname: string) => ({ protocol: 'https:', hostname })
const page = http('localhost')
const url = (value: string) => ({ ok: true, url: value })
const refused = (reason: string) => ({ ok: false, reason })

describe('without VITE_MQTT_URL the host of the page is used', () => {
  test.each([
    ['localhost', 'ws://localhost:9001/'],
    ['192.168.1.5', 'ws://192.168.1.5:9001/'],
    ['laptop.local', 'ws://laptop.local:9001/'],
  ])('%s', (host, expected) => {
    expect(resolveBrokerUrl('', http(host))).toEqual(url(expected))
    expect(resolveBrokerUrl(undefined, http(host))).toEqual(url(expected))
    expect(resolveBrokerUrl('  ', http(host))).toEqual(url(expected))
  })
  test('a public host is refused', () => {
    expect(resolveBrokerUrl('', http('aura.example.com'))).toEqual(refused('not_encrypted'))
  })
  test('an https page is refused, also on localhost', () => {
    expect(resolveBrokerUrl('', https('localhost'))).toEqual(refused('not_encrypted'))
  })
  test('an IPv6 page is refused', () => {
    expect(resolveBrokerUrl('', http('[::1]'))).toEqual(refused('not_encrypted'))
  })
  test('a page without a host is refused', () => {
    expect(resolveBrokerUrl('', { protocol: 'file:', hostname: '' })).toEqual(refused('invalid'))
  })
})

describe('ws:// only on the LAN', () => {
  test.each([
    'localhost',
    '127.0.0.1',
    '10.0.0.1',
    '10.255.255.255',
    '172.16.0.1',
    '172.31.255.255',
    '192.168.1.5',
    'aura.local',
  ])('allows %s', (host) => {
    expect(resolveBrokerUrl(`ws://${host}:9001`, page)).toEqual(url(`ws://${host}:9001/`))
  })
  test('allows upper case .LOCAL', () => {
    expect(resolveBrokerUrl('ws://AURA.LOCAL:9001', page)).toEqual(url('ws://aura.local:9001/'))
  })
  test.each([
    '172.15.0.1',
    '172.32.0.1',
    '192.169.1.1',
    '11.0.0.1',
    '127.0.0.2',
    '8.8.8.8',
    '10.example.com',
    '192.168.1.5.example.com',
    'localhost.example.com',
    'local',
    'aura.local.example.com',
    'aura-local',
    '[::1]',
    '[fe80::1]',
    '[::ffff:192.168.1.5]',
  ])('refuses %s', (host) => {
    expect(resolveBrokerUrl(`ws://${host}:9001`, page)).toEqual(refused('not_encrypted'))
  })
  test('an https page may not use ws://, also not to the LAN', () => {
    expect(resolveBrokerUrl('ws://192.168.1.5:9001', https('aura.example.com'))).toEqual(refused('not_encrypted'))
  })
})

describe('wss://', () => {
  test.each([page, https('aura.example.com')])('is allowed to any host', (from) => {
    expect(resolveBrokerUrl('wss://broker.example.com:8084/mqtt', from)).toEqual(
      url('wss://broker.example.com:8084/mqtt'),
    )
  })
})

describe('broken addresses', () => {
  test.each([
    'ws://192.168.1.256:9001',
    'not an address',
    '192.168.1.5:9001',
    'http://192.168.1.5:9001',
    'mqtt://192.168.1.5:1883',
    'javascript:alert(1)',
    'ws://',
    'ws://192.168.1.5:99999',
    'ws://member@192.168.1.5:9001',
    'wss://member:password@broker.example.com:8084',
    'wss://broker.example.com:8084/mqtt#x',
  ])('refuses %s', (address) => {
    expect(resolveBrokerUrl(address, page)).toEqual(refused('invalid'))
  })
})
