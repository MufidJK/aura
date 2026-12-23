import { readFileSync } from 'node:fs'
import { join } from 'node:path'
import { build as viteBuild, loadConfigFromFile, type Rolldown } from 'vite'
import { afterEach, describe, expect, test, vi } from 'vitest'
import { securityHeaders } from '../tools/security-headers.ts'

const root = join(import.meta.dirname, '..')
const read = (path: string) => readFileSync(join(root, path))

afterEach(() => {
  vi.unstubAllEnvs()
})

const vercel = JSON.parse(read('vercel.json').toString())
const broker = 'wss://broker.example.com:8084/mqtt'

describe('Vercel', () => {
  test('every page gets the same security headers as in the team test, with any wss:// address', () => {
    const { headers } = vercel.headers.find((rule: { source: string }) => rule.source === '/(.*)')
    const sent = Object.fromEntries(headers.map(({ key, value }: Record<string, string>) => [key, value]))
    const expected = securityHeaders(broker)
    expect(sent).toEqual({
      ...expected,
      'Content-Security-Policy': expected['Content-Security-Policy']?.replace('wss://broker.example.com:8084', 'wss:'),
      'X-Robots-Tag': 'noindex',
    })
  })

  test('only main goes online', () => {
    expect(vercel.git.deploymentEnabled).toEqual({ '**': false, main: true })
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
    vi.stubEnv('VITE_MQTT_URL', broker)
    await expect(build()).resolves.toBeTruthy()
  })

  test('the built page itself allows a connection to the broker only', async () => {
    vi.stubEnv('VITE_MQTT_URL', broker)
    const { output } = (await viteBuild({ root, logLevel: 'silent', build: { write: false } })) as Rolldown.RolldownOutput
    const html = output.find((file) => file.fileName === 'index.html')
    const source = html?.type === 'asset' ? String(html.source).replaceAll('&#39;', "'") : ''
    const policy = `<meta http-equiv="Content-Security-Policy" content="connect-src 'self' wss://broker.example.com:8084">`
    expect(source).toContain(policy)
    expect(source.indexOf(policy)).toBeLessThan(source.indexOf('<script'))
  }, 60_000)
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
