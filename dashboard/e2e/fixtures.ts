import { expect, test as base, type Locator, type Page } from '@playwright/test'
import mqtt from 'mqtt'
import { deviceTopics } from '../src/contract/topics.ts'
import { createDevBroker, DEV_DEVICE, DEV_MEMBER, type DevBroker } from '../tools/broker.ts'
import { createDeviceClient } from '../tools/device-client.ts'
import { DeviceSimulator, type Outgoing } from '../tools/device-simulator.ts'
import { RELEASES_URL } from '../src/update/releases.ts'
import { BROKER_PORT, PAGE_PORT } from './ports.ts'

const DEVICE_ID = 'aura-01'
const LONG_AGO_MS = 10 * 60_000
const TICK_MS = 1000

export interface Home {
  broker: DevBroker
  simulator: DeviceSimulator
  /** The clock of the device. */
  now: () => number
  send: (messages: Outgoing[]) => void
  /** Moves the clock of the device to the end of the compressor rest. */
  finishRest: () => void
  /** Moves the clock of the device. */
  skip: (milliseconds: number) => void
  loseDevice: () => void
  /** Without it the device answers, but sends nothing by itself: no `radar/live`. On at the start. */
  setTicking: (on: boolean) => void
}

/** What members sent, as another member hears it. */
export interface Published {
  topic: string
  /** Of a command: `ac_set`, `radar_live`. */
  type: unknown
}

/** Problems that the browser reports. Empty at the end of every test. */
type Problems = string[]

export const test = base.extend<{
  oldFirmware: boolean
  firmwareReleases: string[]
  github: void
  home: Home
  published: Published[]
  problems: Problems
}>({
  /** The device has never sent `radar/setup`, and does not know `radar_live`. */
  oldFirmware: [false, { option: true }],

  /** The versions of the firmware releases on GitHub. No test asks the real GitHub. */
  firmwareReleases: [[], { option: true }],

  github: [
    async ({ page, firmwareReleases }, provide) => {
      const releases = firmwareReleases.map((version) => ({
        tag_name: `firmware-v${version}`,
        draft: false,
        prerelease: false,
        assets: [{ name: `aura-firmware-${version}.bin` }],
      }))
      await page.route(RELEASES_URL, (route) =>
        route.fulfill({ json: releases, headers: { 'access-control-allow-origin': '*' } }),
      )
      await provide()
    },
    { auto: true },
  ],

  // oxlint-disable-next-line no-empty-pattern
  baseURL: async ({}, provide, { parallelIndex }) => {
    await provide(`http://127.0.0.1:${PAGE_PORT + parallelIndex}`)
  },

  home: async ({ oldFirmware }, provide, { parallelIndex }) => {
    const broker = await createDevBroker({ mqttPort: 0, wsPort: BROKER_PORT + parallelIndex, deviceId: DEVICE_ID })
    const simulator = new DeviceSimulator(DEVICE_ID)
    let ahead = 0
    const now = () => Date.now() + ahead
    if (oldFirmware) simulator.toggleOldFirmware(now())
    // It has been on for a while, so the compressor has already rested.
    simulator.connect(now() - LONG_AGO_MS)
    const device = createDeviceClient({
      simulator,
      deviceId: DEVICE_ID,
      host: '127.0.0.1',
      port: broker.mqttPort,
      ...DEV_DEVICE,
      now,
    })
    device.connect()
    let ticking = true
    const timer = setInterval(() => {
      if (ticking) device.send(simulator.tick(now()))
    }, TICK_MS)
    const skip = (milliseconds: number) => {
      ahead += milliseconds
      device.send(simulator.tick(now()))
    }
    await provide({
      broker,
      simulator,
      now,
      send: device.send,
      finishRest: () => skip(180_000),
      skip,
      loseDevice: device.lose,
      setTicking: (on) => {
        ticking = on
      },
    })
    clearInterval(timer)
    // Also when it is still connecting: the broker waits for every open connection before it closes.
    device.lose()
    await broker.close()
  },

  published: async ({ home }, provide) => {
    const listener = await mqtt.connectAsync(`mqtt://127.0.0.1:${home.broker.mqttPort}`, DEV_MEMBER)
    const published: Published[] = []
    const fromDevice = deviceTopics(DEVICE_ID)
    listener.on('message', (topic, payload) => {
      if (!fromDevice.includes(topic)) published.push({ topic, type: JSON.parse(payload.toString()).type })
    })
    await listener.subscribeAsync('aura/#', { qos: 1 })
    await provide(published)
    await listener.endAsync()
  },

  problems: [
    async ({ page }, provide) => {
      const problems: Problems = []
      page.on('console', (message) => {
        if (message.type() === 'error' || message.type() === 'warning') problems.push(message.text())
      })
      page.on('pageerror', (error) => problems.push(error.message))
      await page.exposeFunction('reportViolation', (what: string) => problems.push(`CSP: ${what}`))
      await page.addInitScript(() => {
        document.addEventListener('securitypolicyviolation', (event) => {
          const { reportViolation } = window as unknown as { reportViolation: (what: string) => void }
          reportViolation(`${event.violatedDirective} ${event.blockedURI}`)
        })
      })
      await provide(problems)
      expect(problems, 'console errors and CSP violations').toEqual([])
    },
    { auto: true },
  ],
})

export async function logIn(page: Page): Promise<void> {
  await page.goto('/')
  await page.getByLabel('Email').fill(DEV_MEMBER.username)
  await page.getByLabel('Kata sandi AURA').fill(DEV_MEMBER.password)
  await page.getByRole('button', { name: 'Masuk' }).click()
  await expect(page.getByText('Online', { exact: true })).toBeVisible()
}

/** One of the two navigations is hidden, and a hidden one has no role. */
export const goTo = (page: Page, name: 'Kamar' | 'Tanya' | 'Radar' | 'Pengaturan') => page.getByRole('link', { name }).click()

export const overflow = (page: Page) =>
  page.evaluate(() => document.documentElement.scrollWidth - document.documentElement.clientWidth)

/** How far the lowest thing of the page is above the bar, when scrolled to the end. */
export const roomAboveBar = (page: Page) =>
  page.evaluate(() => {
    document.documentElement.scrollTop = document.documentElement.scrollHeight
    const bar = [...document.querySelectorAll('nav')].find((nav) => getComputedStyle(nav).position === 'fixed')
    const top = bar && bar.offsetHeight > 0 ? bar.getBoundingClientRect().top : innerHeight
    return top - document.querySelector('main')!.getBoundingClientRect().bottom
  })

export const acPanel = (page: Page) => page.getByRole('region', { name: /AC/ })

/**
 * The colors that are really drawn for an element, each with its share of the area.
 * With `middle`, only of a square of that many pixels in the middle.
 */
export async function drawnColors(locator: Locator, middle?: number): Promise<Map<string, number>> {
  const image = (await locator.screenshot({ animations: 'disabled' })).toString('base64')
  // An empty page of its own, so that the page under test and its CSP have no part in it.
  const reader = await locator.page().context().newPage()
  const counts = await reader.evaluate(async ({ data, middle }) => {
    const picture = new Image()
    picture.src = `data:image/png;base64,${data}`
    await picture.decode()
    const canvas = document.createElement('canvas')
    canvas.width = middle ?? picture.width
    canvas.height = middle ?? picture.height
    const context = canvas.getContext('2d')!
    context.drawImage(picture, -Math.floor((picture.width - canvas.width) / 2), -Math.floor((picture.height - canvas.height) / 2))
    const { data: bytes } = context.getImageData(0, 0, canvas.width, canvas.height)
    const found: Record<string, number> = {}
    for (let i = 0; i < bytes.length; i += 4) {
      const color = `rgb(${bytes[i]}, ${bytes[i + 1]}, ${bytes[i + 2]})`
      found[color] = (found[color] ?? 0) + 4 / bytes.length
    }
    return found
  }, { data: image, middle })
  await reader.close()
  return new Map(Object.entries(counts))
}

/** What a token of index.css is now, as rgb(). */
export function tokenColor(page: Page, token: string): Promise<string> {
  return page.evaluate((name) => {
    const probe = document.createElement('i')
    probe.style.color = `var(--${name})`
    document.body.append(probe)
    const { color } = getComputedStyle(probe)
    probe.remove()
    return color
  }, token)
}

export { DEV_MEMBER, expect }
