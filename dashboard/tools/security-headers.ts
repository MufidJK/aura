import { ONLINE_ORIGIN } from '../src/ask/address.ts'

function brokerSource(brokerUrl: string | undefined): string {
  if (!brokerUrl?.trim()) return ' ws://*:9001'
  try {
    const { protocol, host } = new URL(brokerUrl.trim())
    return protocol === 'ws:' || protocol === 'wss:' ? ` ${protocol}//${host}` : ''
  } catch {
    return ''
  }
}

/** Only to see which firmware releases there are: src/update/releases.ts. */
const RELEASES = 'https://api.github.com'

/**
 * What the built page may do. The reasons are in DASHBOARD.md section 9. Only the Android app
 * reaches the assistant at another address than its own: the web page asks its own origin.
 */
export function pagePolicy(brokerUrl: string | undefined, app = false): string {
  return [
    "default-src 'none'",
    "script-src 'self'",
    "style-src 'self'",
    "img-src 'self' data:",
    "font-src 'self'",
    "manifest-src 'self'",
    `connect-src 'self' ${RELEASES}${app ? ` ${ONLINE_ORIGIN}` : ''}${brokerSource(brokerUrl)}`,
    // MQTT.js runs its keepalive timer in a worker that it makes from a blob.
    "worker-src 'self' blob:",
    "base-uri 'none'",
    "form-action 'none'",
  ].join('; ')
}

/** Response headers for the built page. A page cannot forbid frames itself, so only the header does. */
export function securityHeaders(brokerUrl: string | undefined): Record<string, string> {
  return {
    'Content-Security-Policy': `${pagePolicy(brokerUrl)}; frame-ancestors 'none'`,
    'X-Content-Type-Options': 'nosniff',
    'Referrer-Policy': 'no-referrer',
  }
}
