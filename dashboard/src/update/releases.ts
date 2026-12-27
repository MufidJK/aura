import { z } from '../zod.ts'
import { isNewer } from './version.ts'

/** The firmware releases of the team. The security policy of the page allows only this other host. */
export const RELEASES_URL = 'https://api.github.com/repos/MufidJK/aura/releases?per_page=100'

const releasesSchema = z.array(
  z.object({
    tag_name: z.string(),
    draft: z.boolean(),
    prerelease: z.boolean(),
    assets: z.array(z.object({ name: z.string() })),
  }),
)

/** The newest finished firmware release, or null when there is none. The app has releases there too. */
export function newestFirmware(releases: unknown): string | null {
  let newest: string | null = null
  for (const { tag_name, draft, prerelease, assets } of releasesSchema.parse(releases)) {
    const version = /^firmware-v(\d+\.\d+\.\d+)$/.exec(tag_name)?.[1]
    if (version === undefined || draft || prerelease) continue
    // GitHub adds the signed file some minutes after the release.
    if (!assets.some(({ name }) => name === `aura-firmware-${version}.bin`)) continue
    if (newest === null || isNewer(version, newest)) newest = version
  }
  return newest
}

export async function fetchNewestFirmware(signal: AbortSignal): Promise<string | null> {
  const response = await fetch(RELEASES_URL, { signal, credentials: 'omit', referrerPolicy: 'no-referrer' })
  if (!response.ok) throw new Error(`GitHub answered ${response.status}`)
  return newestFirmware(await response.json())
}
