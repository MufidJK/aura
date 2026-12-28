// What the server reads from its environment. None of these names starts with VITE_, so no build
// puts a value into the page.

export const MIN_CODE_LENGTH = 20

export interface Settings {
  /** The team code, or null when there is none or it is too short. */
  code: string | null
  geminiKey: string | null
  groqKey: string | null
  /** Where the weather is asked for, rounded to one decimal (about 11 km). */
  place: { latitude: number; longitude: number } | null
}

const filled = (value: string | undefined): string | null => value?.trim() || null

function degrees(value: string | undefined, limit: number): number | null {
  const number = Number(filled(value) ?? Number.NaN)
  return Number.isFinite(number) && Math.abs(number) <= limit ? Math.round(number * 10) / 10 : null
}

export function readSettings(env: Record<string, string | undefined>): Settings {
  const code = filled(env.AURA_ASK_CODE)
  const latitude = degrees(env.AURA_WEATHER_LATITUDE, 90)
  const longitude = degrees(env.AURA_WEATHER_LONGITUDE, 180)
  return {
    code: code !== null && code.length >= MIN_CODE_LENGTH ? code : null,
    geminiKey: filled(env.GEMINI_API_KEY),
    groqKey: filled(env.GROQ_API_KEY),
    place: latitude === null || longitude === null ? null : { latitude, longitude },
  }
}

/** Never open by accident: without a good code or without any key, the assistant is off. */
export const isOn = ({ code, geminiKey, groqKey }: Settings): boolean =>
  code !== null && (geminiKey !== null || groqKey !== null)
