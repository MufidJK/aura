// A FAKE MODEL for work on a laptop and for tests. It reads the data out of the prompt and answers
// with fixed sentences. Nothing that Vercel builds (api/ and server/) imports this file, and a test
// keeps it that way.

import type { Provider, Providers } from '../server/ask/providers.ts'
import type { roomData } from '../server/ask/prompt.ts'

/** The team code of the development server when there is no key at all. It opens nothing real. */
export const FAKE_CODE = 'kode-contoh-untuk-laptop-saja'

const blockOf = (message: string, name: string) =>
  new RegExp(`<${name}>\\n([\\s\\S]*?)\\n</${name}>`).exec(message)?.[1] ?? ''

export const fakeModel: Provider = async (_model, { user }) => {
  const english = user.startsWith('Language setting of the app: English')
  const { room, weather_outside: weather } = JSON.parse(blockOf(user, 'aura_data')) as ReturnType<typeof roomData>
  const question = blockOf(user, 'aura_question').toLowerCase()
  const pick = (id: string, en: string) => (english ? en : id)
  const written = (value: number | string) => (english ? String(value) : String(value).replace('.', ','))

  let card = 'room'
  let said = pick('belum ada data kamar.', 'there is no room data yet.')
  if (/luar|outside|hujan|rain|cuaca|weather/.test(question)) {
    card = 'weather'
    said =
      typeof weather === 'object'
        ? pick(`di luar ${written(weather.temperature_c)} °C.`, `outside it is ${written(weather.temperature_c)} °C.`)
        : pick('cuaca belum diketahui.', 'the weather is not known.')
  } else if (/orang|siapa|anybody|anyone|somebody|someone/.test(question)) {
    card = 'presence'
    said = pick('aku tidak tahu siapa yang ada di kamar.', 'I do not know who is in the room.')
  } else if ('temperature_c' in room) {
    const forecast = room.cooling_forecast_30_min
    if (/30|menit|minute|nanti|later/.test(question)) {
      card = 'forecast'
      said =
        typeof forecast === 'object'
          ? pick(`30 menit lagi sekitar ${written(forecast.temperature_c)} °C.`, `in 30 minutes about ${written(forecast.temperature_c)} °C.`)
          : pick('belum ada perkiraan.', 'there is no forecast yet.')
    } else if (/\bac\b/.test(question)) {
      card = 'ac'
      const state = { on: pick('AC menyala.', 'the AC is on.'), off: pick('AC mati.', 'the AC is off.') }
      said = room.ac === 'on' || room.ac === 'off' ? state[room.ac] : pick('keadaan AC belum diketahui.', 'the AC state is not known.')
    } else if (typeof room.temperature_c === 'number') {
      said = pick(`sekarang ${written(room.temperature_c)} °C.`, `it is ${written(room.temperature_c)} °C now.`)
    }
  }
  const text = `${pick('Jawaban contoh tanpa model', 'Example answer without a model')}: ${said}`
  return { text: JSON.stringify({ text, card }) }
}

export const fakeProviders: Providers = { gemini: fakeModel, groq: fakeModel }
