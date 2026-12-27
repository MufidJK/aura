// The files of the room recorder: what is kept, where it goes, and the times added by hand.
//
// This is data from somebody's bedroom. Only the fields below are ever written: every record
// is built field by field, never by copying a message.
import { appendFileSync, closeSync, existsSync, fstatSync, openSync, readFileSync, readSync, realpathSync } from 'node:fs'
import { basename, dirname, isAbsolute, join, relative, resolve, sep } from 'node:path'
import type { AcSource, DeviceMessage } from '../src/contract/messages.ts'

export type Power = 'on' | 'off' | 'unknown'

/** What is kept of the device. `ts` is the clock of the device and can be wrong. */
export type Kept =
  | { kind: 'reading'; ts: number | null; temp_c: number | null; humidity_pct: number | null; temp_ok: boolean }
  /** `snapshot`: the first state after a (re)connection, which may only repeat an old change. */
  | { kind: 'ac'; ts?: number | null; power: Power; source: AcSource | 'hand' | null; snapshot?: true }
  | { kind: 'device'; online: boolean; ts: number | null }

/** `at` is when the laptop received it, or for a time by hand, when the AC changed. */
export type RoomRecord = { at: string } & (
  | Kept
  /** The connection of the recorder itself: `false` starts a gap. */
  | { kind: 'recorder'; online: boolean }
)

export const REPO_ROOT = resolve(import.meta.dirname, '..', '..')

/** What of a message is kept, or null. */
export function keptFrom({ kind, body }: DeviceMessage): Kept | null {
  if (kind === 'telemetry') {
    const { ts, temp_c, humidity_pct, temp_ok } = body
    return { kind: 'reading', ts, temp_c, humidity_pct, temp_ok }
  }
  if (kind === 'state') return { kind: 'ac', ts: body.ts, power: body.ac.power, source: body.ac.source }
  if (kind === 'status') return { kind: 'device', online: body.online, ts: body.online ? body.ts : null }
  // The other events change nothing that is kept: an automatic off is also a `state`.
  if (kind === 'event' && body.type === 'remote_seen') {
    const power = body.detail.power
    return power === 'on' || power === 'off' ? { kind: 'ac', ts: body.ts, power, source: 'remote' } : null
  }
  return null
}

/** The path with every link and short name resolved, as far as it exists. */
function onDisk(path: string): string {
  if (existsSync(path)) return realpathSync.native(path)
  const parent = dirname(path)
  return parent === path ? path : join(onDisk(parent), basename(path))
}

/** The full path of the data folder. It throws for a folder inside the repository. */
export function checkOutFolder(path: string): string {
  const full = resolve(path)
  const fromRepo = relative(onDisk(REPO_ROOT), onDisk(full))
  const outside = fromRepo === '..' || fromRepo.startsWith(`..${sep}`) || isAbsolute(fromRepo)
  if (!outside) {
    throw new Error('This is data from a bedroom: --out must be a folder outside the repository.')
  }
  return full
}

const two = (value: number) => String(value).padStart(2, '0')

const localDay = (date: Date) => `${date.getFullYear()}-${two(date.getMonth() + 1)}-${two(date.getDate())}`

/** `2026-12-27T21:05:09+07:00`: readable on the laptop, and still one exact moment. */
export function localTime(milliseconds: number): string {
  const date = new Date(milliseconds)
  const offset = -date.getTimezoneOffset()
  const clock = `${two(date.getHours())}:${two(date.getMinutes())}:${two(date.getSeconds())}`
  const zone = `${offset < 0 ? '-' : '+'}${two(Math.floor(Math.abs(offset) / 60))}:${two(Math.abs(offset) % 60)}`
  return `${localDay(date)}T${clock}${zone}`
}

export function dayFile(folder: string, milliseconds: number): string {
  return join(folder, `room-${localDay(new Date(milliseconds))}.jsonl`)
}

function endsInTheMiddleOfALine(file: string): boolean {
  if (!existsSync(file)) return false
  const open = openSync(file, 'r')
  try {
    const { size } = fstatSync(open)
    const last = Buffer.alloc(1)
    return size > 0 && readSync(open, last, 0, 1, size - 1) === 1 && last[0] !== 0x0a
  } finally {
    closeSync(open)
  }
}

/** One line, written at once: a crash loses at most the line that is being written. */
export function appendRecord(folder: string, at: number, record: RoomRecord): void {
  const file = dayFile(folder, at)
  const start = endsInTheMiddleOfALine(file) ? '\n' : ''
  appendFileSync(file, `${start}${JSON.stringify(record)}\n`, { flush: true })
}

/** The records of one day file. A line that cannot be read is left out. */
export function readRecords(file: string): RoomRecord[] {
  if (!existsSync(file)) return []
  return readFileSync(file, 'utf8')
    .split('\n')
    .flatMap((line) => {
      try {
        const record = JSON.parse(line) as RoomRecord
        return typeof record?.at === 'string' ? [record] : []
      } catch {
        return []
      }
    })
}

export interface ByHandInput {
  power: string
  /** `21:05`, on the clock of the laptop. */
  time: string
  /** `2026-12-26`; today when left out. */
  day?: string
}

/** A time by hand as a record, or an error that says what is wrong with it. */
export function byHand({ power, time, day }: ByHandInput, now: number): { at: number; record: RoomRecord } {
  if (power !== 'on' && power !== 'off') throw new Error('Say "on" or "off", for example: on 21:05')
  const clock = /^([01]?\d|2[0-3]):([0-5]\d)$/.exec(time)
  if (!clock) throw new Error('Give the time as hours and minutes, for example 21:05')
  const wanted = day ?? localDay(new Date(now))
  const [year = 0, month = 0, date = 0] = /^\d{4}-\d\d-\d\d$/.test(wanted) ? wanted.split('-').map(Number) : []
  const moment = new Date(year, month - 1, date, Number(clock[1]), Number(clock[2]))
  // Date accepts 30 February and makes it 2 March.
  if (localDay(moment) !== wanted) throw new Error('Give the day as year-month-day, for example 2026-12-26')
  const at = moment.getTime()
  if (at > now) throw new Error('That time has not happened yet. For an earlier day add --day 2026-12-26.')
  return { at, record: { at: localTime(at), kind: 'ac', power, source: 'hand' } }
}
