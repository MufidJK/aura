function brokerSource(brokerUrl: string | undefined): string {
  if (!brokerUrl?.trim()) return ' ws://*:9001'
  try {
    const { protocol, host } = new URL(brokerUrl.trim())
    return protocol === 'ws:' || protocol === 'wss:' ? ` ${protocol}//${host}` : ''
  } catch {
    return ''
  }
}

/** The only addresses that the page may connect to. */
export function connectPolicy(brokerUrl: string | undefined): string {
  return `connect-src 'self'${brokerSource(brokerUrl)}`
}

/** Response headers for the built page. The reasons are in DASHBOARD.md section 9. */
export function securityHeaders(brokerUrl: string | undefined): Record<string, string> {
  const policy = [
    "default-src 'none'",
    "script-src 'self'",
    "style-src 'self'",
    "img-src 'self' data:",
    "font-src 'self'",
    "manifest-src 'self'",
    connectPolicy(brokerUrl),
    // MQTT.js runs its keepalive timer in a worker that it makes from a blob.
    "worker-src 'self' blob:",
    "base-uri 'none'",
    "form-action 'none'",
    "frame-ancestors 'none'",
  ]
  return {
    'Content-Security-Policy': policy.join('; '),
    'X-Content-Type-Options': 'nosniff',
    'Referrer-Policy': 'no-referrer',
  }
}
