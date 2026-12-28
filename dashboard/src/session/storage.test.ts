import { describe, expect, test } from 'vitest'
import { clearLogin, loadLogin, loadTeamCode, saveLogin, saveTeamCode, type LoginStores } from './storage.ts'

class MemoryStorage {
  items = new Map<string, string>()
  getItem = (key: string) => this.items.get(key) ?? null
  setItem = (key: string, value: string) => void this.items.set(key, value)
  removeItem = (key: string) => void this.items.delete(key)
}

const login = { email: 'member@example.com', password: 'example-only' }
function setup() {
  const tab = new MemoryStorage()
  const device = new MemoryStorage()
  const stores: LoginStores = { tab: () => tab, device: () => device }
  return { tab, device, stores }
}

test('nothing is saved at first', () => {
  expect(loadLogin(setup().stores)).toBeNull()
})

test('by default the login stays in the tab', () => {
  const { tab, device, stores } = setup()
  saveLogin(stores, login, false)
  expect(tab.items.size).toBe(1)
  expect(device.items.size).toBe(0)
  expect(loadLogin(stores)).toEqual(login)
})

test('a remembered login is only on the device', () => {
  const { tab, device, stores } = setup()
  saveLogin(stores, login, true)
  expect(tab.items.size).toBe(0)
  expect(device.items.size).toBe(1)
  expect(loadLogin(stores)).toEqual(login)
})

test('a login without "remember" removes an older remembered one', () => {
  const { device, stores } = setup()
  saveLogin(stores, login, true)
  saveLogin(stores, { ...login, email: 'other@example.com' }, false)
  expect(device.items.size).toBe(0)
})

test('logout clears both places', () => {
  const { tab, device, stores } = setup()
  saveLogin(stores, login, true)
  const [entry] = device.items
  tab.items.set(...entry!)
  clearLogin(stores)
  expect(tab.items.size + device.items.size).toBe(0)
})

describe('broken storage', () => {
  test.each([
    '',
    '{',
    'null',
    '[]',
    '{"email":"member@example.com"}',
    '{"email":1,"password":"x"}',
    '{"email":"","password":"x"}',
    JSON.stringify({ email: 'member@example.com', password: 'x'.repeat(2000) }),
  ])('a broken entry is removed: %s', (text) => {
    const { tab, stores } = setup()
    saveLogin(stores, login, false)
    const key = [...tab.items.keys()][0]!
    tab.items.set(key, text)
    expect(loadLogin(stores)).toBeNull()
    expect(tab.items.size).toBe(0)
  })

  test('a broken entry in the tab does not hide the remembered login', () => {
    const { tab, device, stores } = setup()
    saveLogin(stores, login, true)
    tab.items.set([...device.items.keys()][0]!, '{')
    expect(loadLogin(stores)).toEqual(login)
  })

  test('storage that is blocked does not throw', () => {
    const blocked = () => {
      throw new Error('SecurityError')
    }
    const stores: LoginStores = { tab: blocked, device: blocked }
    expect(loadLogin(stores)).toBeNull()
    expect(() => saveLogin(stores, login, true)).not.toThrow()
    expect(() => clearLogin(stores)).not.toThrow()
  })

  test('one blocked place does not stop the other from being cleared', () => {
    const { device, stores } = setup()
    saveLogin(stores, login, true)
    clearLogin({
      tab: () => {
        throw new Error('SecurityError')
      },
      device: stores.device,
    })
    expect(device.items.size).toBe(0)
  })
})

describe('the team code of the page Tanya', () => {
  test.each([
    [false, 'tab'],
    [true, 'device'],
  ] as const)('is kept where the login is (remember: %s)', (remember, place) => {
    const all = setup()
    saveLogin(all.stores, login, remember)
    saveTeamCode(all.stores, 'kode')
    expect(all[place].items.size).toBe(2)
    expect(all[place === 'tab' ? 'device' : 'tab'].items.size).toBe(0)
    expect(loadTeamCode(all.stores)).toBe('kode')
  })

  test('is removed by a logout, and by the next login', () => {
    const { stores } = setup()
    saveLogin(stores, login, true)
    saveTeamCode(stores, 'kode')
    clearLogin(stores)
    expect(loadTeamCode(stores)).toBeNull()
    saveTeamCode(stores, 'kode')
    saveLogin(stores, login, false)
    expect(loadTeamCode(stores)).toBeNull()
  })

  test('blocked storage does not break anything', () => {
    const blocked = () => {
      throw new Error('blocked')
    }
    const stores: LoginStores = { tab: blocked, device: blocked }
    expect(() => saveTeamCode(stores, 'kode')).not.toThrow()
    expect(loadTeamCode(stores)).toBeNull()
  })
})
