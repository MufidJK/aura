import { securityHeaders } from './tools/security-headers.ts'

const asList = (headers: Record<string, string>) => Object.entries(headers).map(([key, value]) => ({ key, value }))

/**
 * How Vercel builds and serves the page. A file with code, because the security policy names the
 * broker, and its address is a setting of the Vercel project and not in this repository.
 */
export const config = {
  framework: 'vite',
  // Only main goes online. `**` also matches names with a slash, such as mufid/dashboard-hosting.
  git: { deploymentEnabled: { '**': false, main: true } },
  headers: [
    {
      source: '/(.*)',
      headers: asList({ ...securityHeaders(process.env.VITE_MQTT_URL), 'X-Robots-Tag': 'noindex' }),
    },
    // The name of a file in here changes with its content.
    { source: '/assets/(.*)', headers: asList({ 'Cache-Control': 'public, max-age=31536000, immutable' }) },
  ],
}
