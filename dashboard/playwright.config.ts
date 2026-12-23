import { join } from 'node:path'
import { defineConfig } from '@playwright/test'
import { BROKER_PORT, PAGE_PORT, WORKERS } from './e2e/ports.ts'

// Everything that these tests write is in here, and git ignores node_modules.
const output = join(import.meta.dirname, 'node_modules', '.e2e')

const phone = { viewport: { width: 390, height: 844 }, hasTouch: true, isMobile: true }
const laptop = { viewport: { width: 1280, height: 800 } }

/** The built page with its security headers, against the broker and the device of e2e/fixtures.ts. */
export default defineConfig({
  testDir: join(import.meta.dirname, 'e2e'),
  outputDir: join(output, 'results'),
  workers: WORKERS,
  fullyParallel: true,
  forbidOnly: !!process.env.CI,
  reporter: 'list',
  use: { locale: 'id-ID', trace: 'off', screenshot: 'only-on-failure' },
  projects: [
    { name: 'phone-light', use: { ...phone, colorScheme: 'light' } },
    { name: 'phone-dark', use: { ...phone, colorScheme: 'dark' } },
    { name: 'laptop-light', use: { ...laptop, colorScheme: 'light' } },
    { name: 'laptop-dark', use: { ...laptop, colorScheme: 'dark' } },
  ],
  // The address of the broker is a part of the built page, so there is one build for each worker.
  // Each has its own mode, because Vite starts only one server for a project in the same mode.
  webServer: Array.from({ length: WORKERS }, (_, worker) => {
    const build = join(output, `page-${worker}`)
    const port = PAGE_PORT + worker
    const options = `--mode e2e-${worker} --outDir "${build}"`
    return {
      command: [
        `npx vite build ${options} --logLevel warn --emptyOutDir`,
        `npx vite preview ${options} --host 127.0.0.1 --port ${port} --strictPort`,
      ].join(' && '),
      cwd: import.meta.dirname,
      url: `http://127.0.0.1:${port}`,
      env: { VITE_MQTT_URL: `ws://127.0.0.1:${BROKER_PORT + worker}`, VITE_AURA_DEVICE_ID: 'aura-01' },
      reuseExistingServer: false,
    }
  }),
})
