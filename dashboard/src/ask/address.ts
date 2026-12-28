// Where the Tanya page sends a question. Only the Android app needs the full address: it shows the
// page from inside itself.

export const ONLINE_ORIGIN = 'https://aura-bipang.vercel.app'

export const askUrl = (mode: string): string => (mode === 'android' ? `${ONLINE_ORIGIN}/api/ask` : '/api/ask')

/**
 * The page on the home network (`http://` and a LAN address) has no server behind it. `localhost`
 * is the development server, which answers itself.
 */
export function canAsk({ protocol, hostname }: { protocol: string; hostname: string }): boolean {
  return protocol === 'https:' || ['localhost', '127.0.0.1', '[::1]'].includes(hostname)
}
