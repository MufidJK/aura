import { readFileSync } from 'node:fs'
import { join } from 'node:path'
import { loadConfigFromFile } from 'vite'
import { afterEach, describe, expect, test, vi } from 'vitest'

const root = join(import.meta.dirname, '..')
const read = (path: string) => readFileSync(join(root, path))

afterEach(() => {
  vi.unstubAllEnvs()
  vi.resetModules()
})

async function vercelConfig(brokerUrl: string) {
  vi.stubEnv('VITE_MQTT_URL', brokerUrl)
  return (await import('../vercel.ts')).config
}

describe('Vercel', () => {
  test('every page gets the security headers, with the broker of the project setting', async () => {
    const { headers } = await vercelConfig('wss://broker.example.com:8084/mqtt')
    const all = headers.find((rule) => rule.source === '/(.*)')?.headers
    const policy = all?.find((header) => header.key === 'Content-Security-Policy')?.value
    expect(policy).toContain("connect-src 'self' wss://broker.example.com:8084;")
    expect(policy).toContain("frame-ancestors 'none'")
    expect(all).toContainEqual({ key: 'X-Content-Type-Options', value: 'nosniff' })
  })

  test('only main goes online', async () => {
    const { git } = await vercelConfig('')
    expect(git.deploymentEnabled).toEqual({ '**': false, main: true })
  })

  const build = () =>
    loadConfigFromFile({ command: 'build', mode: 'production' }, join(root, 'vite.config.ts'), root, 'silent')

  test.each(['', 'ws://192.168.1.10:9001', 'ws://broker.example.com:8083', 'broker.example.com'])(
    'a build on Vercel stops when the broker address is %j',
    async (brokerUrl) => {
      vi.stubEnv('VERCEL', '1')
      vi.stubEnv('VITE_MQTT_URL', brokerUrl)
      await expect(build()).rejects.toThrow('VITE_MQTT_URL')
    },
  )

  test('it builds with a wss:// address, and a build at home needs none', async () => {
    vi.stubEnv('VITE_MQTT_URL', '')
    vi.stubEnv('VERCEL', '')
    await expect(build()).resolves.toBeTruthy()
    vi.stubEnv('VERCEL', '1')
    vi.stubEnv('VITE_MQTT_URL', 'wss://broker.example.com:8084/mqtt')
    await expect(build()).resolves.toBeTruthy()
  })
})

describe('installing the page', () => {
  const manifest = JSON.parse(read('public/manifest.webmanifest').toString())

  test('every icon is a PNG of the size that the manifest promises', () => {
    for (const icon of manifest.icons) {
      const png = read(`public${icon.src}`)
      expect(png.subarray(1, 4).toString()).toBe('PNG')
      expect(`${png.readUInt32BE(16)}x${png.readUInt32BE(20)}`).toBe(icon.sizes)
    }
  })

  test('the start screen has the background color of the page', () => {
    expect(read('src/index.css').toString()).toContain(`--background: light-dark(${manifest.background_color},`)
  })
})
