export interface PageLocation {
  protocol: string
  hostname: string
}

export type BrokerUrl = { ok: true; url: string } | { ok: false; reason: 'invalid' | 'not_encrypted' }

const BROKER_WEBSOCKET_PORT = 9001

const PRIVATE_IPV4 = /^(10\.\d+|172\.(1[6-9]|2\d|3[01])|192\.168)\.\d+\.\d+$/
const LOCAL_NAME = /^[a-z0-9-]+(\.[a-z0-9-]+)*\.local$/

// `hostname` comes from URL, which already made it lower case and refused addresses such as
// 192.168.1.256, so the numbers do not have to be checked again.
function isLanHost(hostname: string): boolean {
  return (
    hostname === 'localhost' ||
    hostname === '127.0.0.1' ||
    PRIVATE_IPV4.test(hostname) ||
    LOCAL_NAME.test(hostname)
  )
}

/** The broker address, or why it may not be used. The rules are in DASHBOARD.md section 4. */
export function resolveBrokerUrl(envUrl: string | undefined, page: PageLocation): BrokerUrl {
  const address = envUrl?.trim() || `ws://${page.hostname}:${BROKER_WEBSOCKET_PORT}`

  let url: URL
  try {
    url = new URL(address)
  } catch {
    return { ok: false, reason: 'invalid' }
  }
  const isWebSocket = url.protocol === 'ws:' || url.protocol === 'wss:'
  if (!isWebSocket || url.username || url.password || url.hash) {
    return { ok: false, reason: 'invalid' }
  }
  if (url.protocol === 'ws:' && (page.protocol === 'https:' || !isLanHost(url.hostname))) {
    return { ok: false, reason: 'not_encrypted' }
  }
  return { ok: true, url: url.href }
}
