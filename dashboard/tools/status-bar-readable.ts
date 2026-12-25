// Is the clock of Android readable on top of the app? Exit code 0: yes, 1: no.
//   adb exec-out screencap | node tools/status-bar-readable.ts
import { readFileSync } from 'node:fs'
import { pathToFileURL } from 'node:url'

// The minimum of WCAG for large text and icons.
const MIN_CONTRAST = 3
const HEADER_BYTES = 16

function luminance(red: number, green: number, blue: number): number {
  const linear = (value: number) => (value <= 10 ? value / 255 / 12.92 : ((value / 255 + 0.055) / 1.055) ** 2.4)
  return 0.2126 * linear(red) + 0.7152 * linear(green) + 0.0722 * linear(blue)
}

/** The highest contrast in the area of the clock. The input is `screencap` without -p: a header and RGBA pixels. */
export function clockContrast(screen: Buffer): number {
  const width = screen.length < HEADER_BYTES ? 0 : screen.readUInt32LE(0)
  const height = width === 0 ? 0 : screen.readUInt32LE(4)
  if (width === 0 || height === 0 || screen.length < HEADER_BYTES + width * height * 4) {
    throw new Error('This is not a complete picture of `screencap`.')
  }
  let darkest = 1
  let lightest = 0
  for (let y = Math.floor(height * 0.018); y < height * 0.038; y++) {
    for (let x = Math.floor(width * 0.06); x < width * 0.14; x++) {
      const at = HEADER_BYTES + (y * width + x) * 4
      const light = luminance(screen.readUInt8(at), screen.readUInt8(at + 1), screen.readUInt8(at + 2))
      darkest = Math.min(darkest, light)
      lightest = Math.max(lightest, light)
    }
  }
  return (lightest + 0.05) / (darkest + 0.05)
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
  process.exitCode = clockContrast(readFileSync(0)) >= MIN_CONTRAST ? 0 : 1
}
