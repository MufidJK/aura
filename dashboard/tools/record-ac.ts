// An AC time by hand, for when the device did not notice it:
// `npm run record:ac -- --out <folder> on 21:05`
import { existsSync } from 'node:fs'
import { parseArgs } from 'node:util'
import { appendRecord, byHand, checkOutFolder } from './room-log.ts'

const USAGE = `Usage: npm run record:ac -- --out <folder of the recording> on|off <time> [--day <day>]
  on 21:05                    today
  off 23:30 --day 2026-12-26  an earlier day`

try {
  const { values, positionals } = parseArgs({
    options: { out: { type: 'string' }, day: { type: 'string' } },
    allowPositionals: true,
  })
  const [power, time, ...more] = positionals
  if (!values.out || !power || !time || more.length > 0) throw new Error(USAGE)
  const folder = checkOutFolder(values.out)
  // A new folder here would be a typing mistake, and the time would be lost.
  if (!existsSync(folder)) throw new Error('There is no recording in that folder. Use the --out of record:room.')

  const { at, record } = byHand({ power, time, day: values.day }, Date.now())
  appendRecord(folder, at, record)
  console.log(`Saved by hand: AC ${power} at ${record.at.slice(0, 10)} ${record.at.slice(11, 16)}.`)
} catch (error) {
  console.error((error as Error).message)
  process.exit(1)
}
