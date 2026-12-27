/** "0.3.0", or with an ending such as "0.3.0-dev": a build that is older than the release. */
const VERSION = /^(0|[1-9]\d{0,2})\.(0|[1-9]\d{0,2})\.(0|[1-9]\d{0,2})(-.+)?$/

function numbersOf(version: string): number[] | null {
  const match = VERSION.exec(version)
  if (match === null) return null
  const [, major, minor, patch, ending] = match
  return [Number(major), Number(minor), Number(patch), ending === undefined ? 1 : 0]
}

/** False too when one of them is not a version. The device decides again (OTA.md section 5). */
export function isNewer(version: string, than: string): boolean {
  const [a, b] = [numbersOf(version), numbersOf(than)]
  if (a === null || b === null) return false
  const first = a.findIndex((number, i) => number !== b[i])
  return first !== -1 && a[first]! > b[first]!
}
