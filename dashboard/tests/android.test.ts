import { execFileSync } from 'node:child_process'
import { readdirSync, readFileSync, rmSync } from 'node:fs'
import { tmpdir } from 'node:os'
import { join } from 'node:path'
import { build as viteBuild, loadConfigFromFile, type Rolldown } from 'vite'
import { afterEach, describe, expect, test, vi } from 'vitest'
import { makeSigningKey } from '../tools/make-signing-key.ts'
import { pagePolicy } from '../tools/security-headers.ts'
import { clockContrast } from '../tools/status-bar-readable.ts'

const root = join(import.meta.dirname, '..')
const read = (path: string) => readFileSync(join(root, path)).toString()
const resource = (path: string) => read(`android/app/src/main/res/${path}`)

const broker = 'wss://broker.example.com:8084/mqtt'

afterEach(() => {
  vi.unstubAllEnvs()
})

describe('the page in the app', () => {
  const build = async (mode: string) => {
    vi.stubEnv('VITE_MQTT_URL', broker)
    const options = { root, mode, logLevel: 'silent', build: { write: false } } as const
    const { output } = (await viteBuild(options)) as Rolldown.RolldownOutput
    const html = output.find((file) => file.fileName === 'index.html')
    const code = output.map((file) => (file.type === 'chunk' ? file.code : '')).join('\n')
    return { html: html?.type === 'asset' ? String(html.source).replaceAll('&#39;', "'") : '', code }
  }

  test('it carries the whole security policy, because an app has no response headers', async () => {
    const { html, code } = await build('android')
    const policy = `<meta http-equiv="Content-Security-Policy" content="${pagePolicy(broker, true)}">`
    expect(html).toContain(policy)
    expect(html.indexOf(policy)).toBeLessThan(html.indexOf('<script'))
    expect(code).toContain('backButton')
  }, 60_000)

  test('the page for browsers has nothing of the app in it', async () => {
    const { code } = await build('production')
    expect(code).not.toContain('backButton')
    expect(code).not.toContain('Capacitor')
  }, 60_000)

  test.each(['', 'ws://192.168.1.10:9001', 'broker.example.com'])(
    'a build of the app stops when the broker address is %j',
    async (brokerUrl) => {
      vi.stubEnv('VITE_MQTT_URL', brokerUrl)
      const load = loadConfigFromFile({ command: 'build', mode: 'android' }, join(root, 'vite.config.ts'), root, 'silent')
      await expect(load).rejects.toThrow('VITE_MQTT_URL')
    },
  )
})

describe('the Android project', () => {
  const manifest = read('android/app/src/main/AndroidManifest.xml')

  test('the ID of the app is the same everywhere, and it is the one of the first release', () => {
    const id = 'io.github.mufidjk.aura'
    expect(JSON.parse(read('capacitor.config.json')).appId).toBe(id)
    expect(read('android/app/build.gradle')).toContain(`applicationId "${id}"`)
  })

  test('the saved login is in no backup, and the app may only use the internet', () => {
    expect(manifest).toContain('android:allowBackup="false"')
    expect(manifest).toContain('android:dataExtractionRules="@xml/data_extraction_rules"')
    expect(manifest).toContain('android:usesCleartextTraffic="false"')
    expect(manifest.match(/<uses-permission.*/g)).toEqual([
      '<uses-permission android:name="android.permission.INTERNET" />',
    ])
  })

  test('the screen before the page is drawn has the background color of the page', () => {
    const color = (path: string) => /name="page">(#\w+)</.exec(resource(path))?.[1]?.toLowerCase()
    expect(read('src/index.css')).toContain(
      `--background: light-dark(${color('values/colors.xml')}, ${color('values-night/colors.xml')});`,
    )
  })
})

describe('the check of the status bar in the emulator', () => {
  const screen = (background: number[], clock: number[]) => {
    const [width, height] = [100, 200]
    const picture = Buffer.alloc(16 + width * height * 4)
    picture.writeUInt32LE(width, 0)
    picture.writeUInt32LE(height, 4)
    for (let at = 16; at < picture.length; at += 4) picture.set([...background, 255], at)
    picture.set([...clock, 255], 16 + (5 * width + 10) * 4)
    return picture
  }
  const lightPage = [0xe9, 0xef, 0xf0]

  test('it sees a white clock on the light page, and accepts a dark one', () => {
    expect(clockContrast(screen(lightPage, [255, 255, 255]))).toBeLessThan(3)
    expect(clockContrast(screen(lightPage, [40, 40, 40]))).toBeGreaterThan(3)
    expect(clockContrast(screen([0x0d, 0x19, 0x1d], [255, 255, 255]))).toBeGreaterThan(3)
  })

  test('half a picture is an error and not an answer', () => {
    expect(() => clockContrast(screen(lightPage, lightPage).subarray(0, 5000))).toThrow('complete picture')
  })
})

describe('the signing key', () => {
  const folder = join(tmpdir(), `aura-key-${process.pid}`)
  afterEach(() => rmSync(folder, { recursive: true, force: true }))

  test('it makes one key and the text of both secrets, and leaves nothing without a password', () => {
    makeSigningKey(folder, 'openssl')
    const file = (name: string) => readFileSync(join(folder, name))
    expect(readdirSync(folder).sort()).toEqual(['AURA_KEYSTORE_BASE64.txt', 'AURA_KEYSTORE_PASSWORD.txt', 'aura.p12'])
    expect(Buffer.from(file('AURA_KEYSTORE_BASE64.txt').toString(), 'base64').equals(file('aura.p12'))).toBe(true)

    const env = { ...process.env, PASSWORD: file('AURA_KEYSTORE_PASSWORD.txt').toString() }
    const args = ['pkcs12', '-in', join(folder, 'aura.p12'), '-passin', 'env:PASSWORD', '-nokeys']
    expect(execFileSync('openssl', args, { env }).toString()).toContain('friendlyName: aura')

    expect(() => makeSigningKey(folder, 'openssl')).toThrow('already exists')
  }, 60_000)

  test('it refuses a folder in this public repository', () => {
    expect(() => makeSigningKey(join(root, 'key'))).toThrow('outside the repository')
  })
})
