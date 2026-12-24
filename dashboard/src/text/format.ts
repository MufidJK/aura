const LOCALE = 'id-ID'

const oneDecimal = new Intl.NumberFormat(LOCALE, {
  minimumFractionDigits: 1,
  maximumFractionDigits: 1,
})
const twoDecimals = new Intl.NumberFormat(LOCALE, {
  minimumFractionDigits: 2,
  maximumFractionDigits: 2,
})
const upToTwoDecimals = new Intl.NumberFormat(LOCALE, { maximumFractionDigits: 2 })
const whole = new Intl.NumberFormat(LOCALE, { maximumFractionDigits: 0 })
// No time zone is given, so these use the one of the viewer.
const clock = new Intl.DateTimeFormat(LOCALE, { hour: '2-digit', minute: '2-digit' })
const clockWithSeconds = new Intl.DateTimeFormat(LOCALE, {
  hour: '2-digit',
  minute: '2-digit',
  second: '2-digit',
})
const day = new Intl.DateTimeFormat(LOCALE, { day: 'numeric', month: 'short' })

export const formatTemperature = (celsius: number): string => oneDecimal.format(celsius)
export const formatWhole = (value: number): string => whole.format(value)
export const formatDistance = (centimetres: number): string =>
  `${oneDecimal.format(centimetres / 100)} m`

/** Metres without the unit, because the radar page sets the "m" in another size. */
export const formatMetres = (centimetres: number): string => twoDecimals.format(centimetres / 100)

/** Only the decimals that it needs: "6 m", "4,5 m", "5,25 m". */
export const formatShortMetres = (centimetres: number): string => `${upToTwoDecimals.format(centimetres / 100)} m`
export const formatSecond = (at: number): string => clockWithSeconds.format(at)

/** Only the time for today, and also the date for any other day. */
export function formatMoment(at: number, now: number): string {
  const time = clock.format(at)
  const isToday = new Date(at).toDateString() === new Date(now).toDateString()
  return isToday ? time : `${day.format(at)} ${time}`
}

/** A length of time in words: "7 menit", "1 jam", "1 menit 30 detik". */
export function formatDuration(seconds: number): string {
  if (seconds >= 3600 && seconds % 3600 === 0) return `${seconds / 3600} jam`
  const minutes = Math.floor(seconds / 60)
  const rest = Math.round(seconds % 60)
  if (rest === 0) return `${minutes} menit`
  return minutes === 0 ? `${rest} detik` : `${minutes} menit ${rest} detik`
}

export function formatCountdown(seconds: number): string {
  return `${Math.floor(seconds / 60)}:${String(seconds % 60).padStart(2, '0')}`
}
