import { getLanguage, type Language } from './language.ts'

const LOCALES: Record<Language, string> = { id: 'id-ID', en: 'en-GB' }

function formatters(locale: string) {
  return {
    oneDecimal: new Intl.NumberFormat(locale, { minimumFractionDigits: 1, maximumFractionDigits: 1 }),
    twoDecimals: new Intl.NumberFormat(locale, { minimumFractionDigits: 2, maximumFractionDigits: 2 }),
    upToTwoDecimals: new Intl.NumberFormat(locale, { maximumFractionDigits: 2 }),
    whole: new Intl.NumberFormat(locale, { maximumFractionDigits: 0 }),
    // No time zone is given, so these use the one of the viewer.
    clock: new Intl.DateTimeFormat(locale, { hour: '2-digit', minute: '2-digit', hourCycle: 'h23' }),
    clockWithSeconds: new Intl.DateTimeFormat(locale, {
      hour: '2-digit',
      minute: '2-digit',
      second: '2-digit',
      hourCycle: 'h23',
    }),
    day: new Intl.DateTimeFormat(locale, { day: 'numeric', month: 'short' }),
  }
}

const FORMATS: Record<Language, ReturnType<typeof formatters>> = {
  id: formatters(LOCALES.id),
  en: formatters(LOCALES.en),
}

const current = () => FORMATS[getLanguage()]

export const formatTemperature = (celsius: number): string => current().oneDecimal.format(celsius)
export const formatWhole = (value: number): string => current().whole.format(value)
export const formatDistance = (centimetres: number): string =>
  `${current().oneDecimal.format(centimetres / 100)} m`

/** Metres without the unit, because the radar page sets the "m" in another size. */
export const formatMetres = (centimetres: number): string => current().twoDecimals.format(centimetres / 100)

/** Only the decimals that it needs: "6 m", "4,5 m", "5,25 m". */
export const formatShortMetres = (centimetres: number): string =>
  `${current().upToTwoDecimals.format(centimetres / 100)} m`
export const formatSecond = (at: number): string => current().clockWithSeconds.format(at)

/** Only the time for today, and also the date for any other day. */
export function formatMoment(at: number, now: number): string {
  const { clock, day } = current()
  const time = clock.format(at)
  const isToday = new Date(at).toDateString() === new Date(now).toDateString()
  return isToday ? time : `${day.format(at)} ${time}`
}

export function formatCountdown(seconds: number): string {
  return `${Math.floor(seconds / 60)}:${String(seconds % 60).padStart(2, '0')}`
}
