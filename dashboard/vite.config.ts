import { fileURLToPath } from 'node:url'
import tailwindcss from '@tailwindcss/vite'
import react from '@vitejs/plugin-react'
import { loadEnv, type Plugin } from 'vite'
import { defineConfig } from 'vitest/config'
import { resolveBrokerUrl } from './src/connection/broker-url.ts'
import { isDeviceId } from './src/contract/topics.ts'
import { askInDevelopment } from './tools/ask-dev.ts'
import { pagePolicy, securityHeaders } from './tools/security-headers.ts'

/**
 * Writes the security policy into the built page. The Android app has no response headers. On Vercel
 * the headers allow any broker: vercel.json is public and has no access to the project settings.
 */
function policyInPage(brokerUrl: string | undefined, app: boolean): Plugin {
  const attrs = { 'http-equiv': 'Content-Security-Policy', content: pagePolicy(brokerUrl, app) }
  return {
    name: 'aura-page-policy',
    apply: 'build',
    transformIndexHtml: () => [{ tag: 'meta', attrs, injectTo: 'head-prepend' }],
  }
}

export default defineConfig(({ mode }) => {
  const env = loadEnv(mode, import.meta.dirname)
  if (env.VITE_AURA_DEVICE_ID && !isDeviceId(env.VITE_AURA_DEVICE_ID)) {
    throw new Error('VITE_AURA_DEVICE_ID is not a valid device ID. See .env.example.')
  }
  // Vercel sets VERCEL. Without this check, a forgotten setting is a page or an app that cannot log in.
  const published = process.env.VERCEL || mode === 'android'
  if (published && !resolveBrokerUrl(env.VITE_MQTT_URL, { protocol: 'https:', hostname: 'localhost' }).ok) {
    throw new Error('VITE_MQTT_URL must be the wss:// address of the broker. See README.md.')
  }
  return {
    plugins: [
      react(),
      tailwindcss(),
      policyInPage(env.VITE_MQTT_URL, mode === 'android'),
      // Every name of .env, also the ones without VITE_. They stay in the development server.
      askInDevelopment(() => loadEnv(mode, import.meta.dirname, '')),
    ],
    resolve: {
      alias: { '@': fileURLToPath(new URL('./src', import.meta.url)) },
    },
    // Files stay files: a font inside the CSS would need `data:` in the security policy.
    build: {
      assetsInlineLimit: 0,
      rolldownOptions: {
        output: {
          // MQTT.js is half of the code and rarely changes, so browsers can keep it.
          codeSplitting: { groups: [{ name: 'mqtt', test: /node_modules[\\/]mqtt[\\/]/ }] },
        },
      },
    },
    // The development server shows source files, so it never leaves this laptop.
    server: { host: 'localhost' },
    preview: {
      headers: securityHeaders(env.VITE_MQTT_URL),
      allowedHosts: ['.local'],
    },
    test: {
      projects: [
        { test: { name: 'unit', environment: 'node', include: ['src/**/*.test.ts'] } },
        { test: { name: 'screens', environment: 'jsdom', include: ['src/**/*.test.tsx'], setupFiles: ['./src/test-setup.ts'] } },
        { test: { name: 'integration', environment: 'node', include: ['tests/**/*.test.ts'] } },
      ],
    },
  }
})
