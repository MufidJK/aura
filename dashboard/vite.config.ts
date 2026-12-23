import { fileURLToPath } from 'node:url'
import tailwindcss from '@tailwindcss/vite'
import react from '@vitejs/plugin-react'
import { loadEnv, type Plugin } from 'vite'
import { defineConfig } from 'vitest/config'
import { resolveBrokerUrl } from './src/connection/broker-url.ts'
import { isDeviceId } from './src/contract/topics.ts'
import { connectPolicy, securityHeaders } from './tools/security-headers.ts'

/**
 * Writes the address of the broker into the security policy of the built page. The headers in
 * vercel.json cannot name it: that file is public and has no access to the project settings.
 */
function brokerPolicy(brokerUrl: string | undefined): Plugin {
  const attrs = { 'http-equiv': 'Content-Security-Policy', content: connectPolicy(brokerUrl) }
  return {
    name: 'aura-broker-policy',
    apply: 'build',
    transformIndexHtml: () => [{ tag: 'meta', attrs, injectTo: 'head-prepend' }],
  }
}

export default defineConfig(({ mode }) => {
  const env = loadEnv(mode, import.meta.dirname)
  if (env.VITE_AURA_DEVICE_ID && !isDeviceId(env.VITE_AURA_DEVICE_ID)) {
    throw new Error('VITE_AURA_DEVICE_ID is not a valid device ID. See .env.example.')
  }
  // Vercel sets VERCEL. Without this check, a forgotten setting is a page that cannot log in.
  if (process.env.VERCEL && !resolveBrokerUrl(env.VITE_MQTT_URL, { protocol: 'https:', hostname: 'vercel.app' }).ok) {
    throw new Error('VITE_MQTT_URL must be the wss:// address of the broker. Set it in the Vercel project.')
  }
  return {
    plugins: [react(), tailwindcss(), brokerPolicy(env.VITE_MQTT_URL)],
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
