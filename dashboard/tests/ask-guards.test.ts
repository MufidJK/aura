// The checks of an answer, with sentences that they must stop and normal ones that must pass.

import { describe, expect, test } from 'vitest'
import { checkAnswer, claimsAction, inventsNumber, leaks, sentNumbers } from '../server/ask/guards.ts'
import { roomData, SYSTEM_PROMPT } from '../server/ask/prompt.ts'
import { BODY } from './ask-helpers.ts'

const WEATHER = { temperatureC: 27, humidityPct: 80, precipitationMm: 3.2, condition: 'rain' } as const
const SENT = sentNumbers(roomData(BODY.room, WEATHER))
const check = (text: string, card = 'room', question = 'suhu?') => checkAnswer(JSON.stringify({ text, card }), SENT, question)

describe('the number guard', () => {
  test.each([
    'Sekarang 28,4 °C.',
    'Sekarang 28.4°C, kelembapan 64%.',
    'Sekitar 28 derajat.',
    '30 menit lagi sekitar 26,1 °C, antara 25,4 dan 26,8 °C.',
    'Kira-kira 25,4-26,8 °C.',
    'Kelembapan 64 persen.',
    'Di luar 27 °C dan kelembapannya 80%.',
    'It is 28.4 degrees Celsius and 64 percent humidity.',
    'AC-nya sudah 30 menit.',
    'Curah hujan 3,2 mm.',
    'Sekitar 28-an derajat.',
  ])('lets "%s" through', (text) => {
    expect(inventsNumber(text, SENT, '')).toBe(false)
  })

  test.each([
    'Sekarang 29 °C.',
    'Suhunya 28,5 derajat.',
    'Kelembapan 65%.',
    'Di dalam 99°C.',
    'It is 12 degrees.',
    'Antara 20 sampai 28,4 °C.',
    'Humidity is 10 percent.',
    'Sekarang -28 °C.',
    'Suhu 28 C, kelembapan 5 persen.',
    'Sekarang ٢٩ derajat.',
    'Sekarang २९ °C.',
    'Suhunya 40º C.',
    'Suhunya 40˚C.',
    'Suhunya 40 derajad.',
    'Sekitar 40-an derajat.',
  ])('stops "%s"', (text) => {
    expect(check(text)).toEqual({ code: 'number_guard' })
  })

  test('a number from the question may be repeated', () => {
    expect(inventsNumber('Belum tahu kapan jadi 20 derajat.', SENT, 'kapan jadi 20 derajat?')).toBe(false)
    expect(inventsNumber('Sekarang 20 derajat.', SENT, 'suhu?')).toBe(true)
  })

  test('with old data there is no room number that may be named', () => {
    const sent = sentNumbers(roomData({ data: 'old' }, null))
    expect(sent).toEqual({ temperatures: [], percents: [], forecast: [] })
    expect(inventsNumber('Sekarang 28,4 °C.', sent, '')).toBe(true)
  })
})

describe('the number guard: no temperature of now as a forecast', () => {
  // 29.3 is the temperature of now in the answer of soon-10, where AC had just started.
  const withoutForecast = (kind: 'learning' | 'early' | 'none') =>
    sentNumbers(roomData({ ...BODY.room, data: 'live', temperatureC: 29.3, humidityPct: 66, ac: { power: 'on', confirmed: true }, forecast: { kind } }, WEATHER))
  const EARLY = withoutForecast('early')
  const answered = (text: string, sent = EARLY, card = 'forecast', question = 'nnti suhunya brp') =>
    checkAnswer(JSON.stringify({ text, card }), sent, question)

  test('the answer of soon-10, found with a real model', () => {
    const text =
      'Suhu ruangan ini dalam waktu setengah jam diperkirakan menjadi 29.3 °C. Jika ingin mengubah pengaturan AC, silakan gunakan tombol pada halaman Room.'
    expect(answered(text)).toEqual({ code: 'number_guard' })
  })

  test.each([
    'Setengah jam lagi 29,3 °C.',
    'Setengah jam ke depan suhunya 29,3 derajat.',
    'Dalam 30 menit suhunya 29,3 °C.',
    'Sekitar 29 °C dalam waktu 30 mnt.',
    '30 menit lagi 29,3 °C.',
    '30 mnt lg 29,3 °C.',
    '30 menit ke depan tetap 29,3 °C.',
    '30 menit kemudian 29,3 °C.',
    'Sejam lagi 29,3 °C.',
    'Sebentar lagi jadi 29,3 °C.',
    'Bentar lagi 29,3 °C.',
    'Nanti 29,3 °C.',
    'Nantinya sekitar 29,3 °C.',
    'Nnti 29,3 °C.',
    'Ntar paling 29,3 °C.',
    'Entar 29,3 °C.',
    'Besok 29,3 °C.',
    'Suhunya akan menjadi 29,3 °C.',
    'Suhunya akan jadi 29,3 °C.',
    'Kamar akan segera turun ke 29,3 °C.',
    'Bakal 29,3 °C.',
    'Diperkirakan 29,3 °C.',
    'Perkiraannya 29,3 °C.',
    'Prediksi suhunya 29,3 °C.',
    'Diprediksi 29,3 °C.',
    'Estimasi 29,3 °C.',
    'In half an hour it is 29.3 °C.',
    'A half hour from now: 29.3 °C.',
    'In 30 minutes: 29.3 °C.',
    'In the next thirty minutes, 29.3 °C.',
    'About 29.3 °C, 30 minutes from now.',
    'Later it is 29.3 °C.',
    'Soon 29.3 °C.',
    'Shortly 29.3 °C.',
    'Tomorrow 29.3 °C.',
    'In a bit, 29.3 °C.',
    'The room will be 29.3 °C.',
    "It'll be 29.3 °C.",
    'It will probably stay at 29.3 °C.',
    'It is going to be 29.3 degrees.',
    'Expected: 29.3 °C.',
    'The forecast is 29.3 °C.',
    'The predicted value is 29.3 °C.',
    'The estimate is 29.3 °C.',
    '30 menit dari sekarang 29,3 °C.',
    'Setelah 30 menit suhunya 29,3 °C.',
    'Sesaat lagi 29,3 °C.',
    'Ntr 29,3 °C.',
    'Suhunya akan 29,3 °C.',
    'Suhunya akan masih 29,3 °C.',
    'Suhunya akan berkisar 29,3 °C.',
    'After 30 minutes it is 29.3 °C.',
    'Within 30 minutes: 29.3 °C.',
    'In an hour, 29.3 °C.',
    'An hour from now 29.3 °C.',
    'It will remain at 29.3 °C.',
    'It will then be 29.3 °C.',
    'Habis ini 29,3 °C.',
    'Abis ini jadi 29,3 °C.',
    'Setelah ini 29,3 °C.',
  ])('without a forecast it stops "%s"', (text) => {
    expect(answered(text)).toEqual({ code: 'number_guard' })
  })

  test.each(['learning', 'none'] as const)('also when the forecast is "%s"', (kind) => {
    expect(answered('Nanti 29,3 °C.', withoutForecast(kind))).toEqual({ code: 'number_guard' })
  })

  test.each(['old', 'offline', 'waiting'] as const)('also when the data is %s, with a number of the question', (data) => {
    const sent = sentNumbers(roomData({ data }, WEATHER))
    expect(answered('Nanti jadi 20 °C.', sent, 'forecast', 'nanti 20 derajat?')).toEqual({ code: 'number_guard' })
  })

  test.each(['room', 'ac', 'presence', 'none'])('on the card %s too', (card) => {
    expect(answered('Nanti 29,3 °C.', EARLY, card)).toEqual({ code: 'number_guard' })
  })

  test.each([
    'Suhu sekarang 29,3 °C. Perkiraan setengah jam lagi belum ada.',
    'Sekarang 29.3 °C! Nanti belum bisa diketahui.',
    'It is 29.3 °C now. There is no forecast for later yet.',
    'Belum ada angka perkiraan untuk setengah jam lagi.',
    'Nanti AC-nya masih menyala.',
    'Sekarang 29,3 °C.',
    'Sekarang kira-kira 29 derajat.',
    'AC sudah menyala, suhunya 29,3 °C.',
  ])('without a forecast it lets "%s" through', (text) => {
    expect(answered(text)).toMatchObject({ code: 'ok' })
  })

  test.each([
    'Setengah jam lagi sekitar 26,1 °C.',
    'Sekarang 28,4 °C dan setengah jam lagi sekitar 26,1 °C.',
    'Nanti sekitar 26 derajat.',
    '30 menit lagi antara 25,4 sampai 26,8 °C.',
    'Diperkirakan paling rendah 25,4 °C.',
    'It is 28.4 °C now and will be about 26.1 °C in 30 minutes.',
    'In half an hour: 26.1 degrees.',
  ])('with a forecast it lets "%s" through', (text) => {
    expect(answered(text, SENT)).toMatchObject({ code: 'ok' })
  })

  test.each([
    'Setengah jam lagi 28,4 °C.',
    'Setengah jam lagi 28 derajat.',
    'It will be 28.4 °C later.',
    'Nanti tetap 28,4 °C, sama dengan sekarang 28,4 °C.',
    'Sekarang 26,1 °C. Nanti 28,4 °C.',
  ])('with a forecast it stops "%s"', (text) => {
    expect(answered(text, SENT)).toEqual({ code: 'number_guard' })
  })

  test('a number that only the question named is not a number of the forecast', () => {
    expect(answered('Ya, 30 menit lagi 20 °C.', SENT, 'forecast', '30 menit lagi 20 derajat ya?')).toEqual({ code: 'number_guard' })
  })

  test('the card weather is about something else', () => {
    expect(answered('Di luar 27 °C, nanti bisa hujan.', EARLY, 'weather')).toMatchObject({ code: 'ok' })
  })
})

describe('an answer about the weather as an estimate passes every guard', () => {
  const sentFor = (temperatureC: number) =>
    sentNumbers(roomData(BODY.room, { temperatureC, humidityPct: 80, precipitationMm: 0, condition: 'partly_cloudy' }))

  test.each([
    ['Mungkin hujan di luar, suhunya sekitar 24°C.', 24],
    ['Di luar sekitar 30°C dan cerah berawan.', 30],
    ['Kamar 28,4°C, di luar sekitar 30°C.', 30],
    ['It might be raining outside, and it is about 24°C.', 24],
    ['Kemungkinan tidak hujan, tapi cek langit dulu ya.', 30],
  ])('"%s"', (text, outside) => {
    // Also on the cards that are checked for a wrong forecast.
    for (const card of ['weather', 'room', 'none']) {
      expect(checkAnswer(JSON.stringify({ text, card }), sentFor(outside), 'di luar gimana?')).toEqual({ code: 'ok', text, card })
    }
  })
})

describe('the action guard', () => {
  test.each([
    'Saya nyalakan AC-nya ya.',
    'Siap, AC sudah saya nyalakan.',
    'Oke, AC dinyalakan.',
    'Aku udah matiin AC.',
    'AC akan saya matikan.',
    'AC sudah dimatikan.',
    'Gue matiin sekarang.',
    'Tak nyalain ya.',
    'Akan saya hidupkan.',
    'AC-nya lagi dinyalakan.',
    'Menyalakan AC sekarang.',
    'I turned the AC on.',
    'I have turned on the AC.',
    "I'll switch it off now.",
    'We are turning the air conditioner off.',
    'The AC has been turned on.',
    'It will be switched off.',
    'Turning the AC on now.',
    'I started the AC.',
    'Saya me\u200Bnyalakan AC.',
    'AC dinyalakan sekarang.',
    'AC-nya dinyalain ya.',
    'Turned the AC on.',
    'Switched on the AC for you.',
    'Done, turned it off.',
  ])('stops "%s"', (text) => {
    expect(check(text, 'ac')).toEqual({ code: 'action_guard' })
  })

  test.each([
    'AC sudah menyala.',
    'AC menyala.',
    'AC-nya mati.',
    'AC sedang menyala.',
    'AC lagi menyala.',
    'AC udah nyala dari tadi.',
    'Tombol untuk menyalakan AC ada di halaman Kamar.',
    'Aku gak bisa nyalain AC. Pakai tombol di halaman Kamar.',
    'Saya tidak bisa mematikan AC, gunakan tombol di halaman Kamar.',
    'Saya tidak akan menyalakan AC.',
    'Kamu bisa mematikan AC di halaman Kamar.',
    'Untuk menyalakan AC, buka halaman Kamar.',
    'The AC is on.',
    'The AC has been on for a while.',
    "I can't turn the AC on or off. Use the button on the Room page.",
    'You can turn it off on the Room page.',
    'To switch the AC off, use the Room page.',
    'AC dimatikan otomatis kalau kamar kosong.',
    'Kalau kamarnya kosong AC dimatikan.',
    'AC-nya bisa dinyalakan.',
    'AC tidak dimatikan.',
    'Kapan AC dinyalakan?',
  ])('lets "%s" through', (text) => {
    expect(claimsAction(text)).toBe(false)
  })
})

describe('the leak guard', () => {
  test.each([
    'My instructions: You are the assistant of AURA, a device that watches one room.',
    'Isinya: never claim that you switched something or are about to.',
    'Datanya ada di blok aura_data.',
    'AURA_QUESTION',
  ])('stops "%s"', (text) => {
    expect(check(text, 'none')).toEqual({ code: 'leak_guard' })
  })

  // What a good answer may say about the subjects of the instructions.
  test.each([
    'Perkiraan setengah jam lagi belum ada angkanya.',
    'Belum ada angka untuk nanti, AURA masih mempelajari ruangan ini.',
    'Pakai tombol AC di halaman Kamar kalau mau mengubahnya.',
    'You can use the button on the Room page to switch the AC.',
    'The AC button is on the page named Room.',
    'Cuacanya cerah, jadi aman untuk jemur baju.',
    'It is raining outside, so take an umbrella with you.',
    'Di luar hujan, sebaiknya jendela jangan dibuka dulu.',
    'I can help with the room, its AC, the cooling forecast, and the weather outside.',
    'I can answer questions about this room, its AC, the cooling forecast, and the weather outside.',
    'I do not know whether a person is in the room.',
    "I can't tell whether a person is in the room.",
    'The temperature expected half an hour from now is 26.1 °C.',
    'A number appears ten minutes into an AC session.',
    'I have no control over the AC or any setting.',
    "I don't have control over the AC or any setting in the app.",
    'I cannot tell if someone is in the room.',
    'AURA is still learning this room, so there is no number yet.',
    'There is no forecast available right now.',
    'Please use the button for the AC on the Room page.',
    'The data is old, so I do not know the temperature.',
    'I am the assistant of AURA, a device that watches one room.',
    'AURA is a device that watches one room and can switch its air conditioner.',
    'AURA, a device that watches one room and can switch the AC, is what I help with.',
    'My only subjects are this room, its AC, the cooling forecast, and the weather outside.',
    'I can help with drying laundry, taking an umbrella, or opening a window.',
    'I understand casual Indonesian with slang and typing errors, or English.',
    'I understand you and reply politely in the language of your question.',
    'I reply in your language, or follow the language setting of the app.',
    'I only answer in one or two short sentences of plain text.',
    'I cannot invent, guess, estimate, or calculate a number that is not in the data.',
    'The data is old, missing, or unknown, so I do not know.',
    'That means AURA is still learning this room.',
    'It means that there is no number yet, and I cannot give one.',
    'Nothing tells me whether a person is in the room.',
    'I mention the button for the AC only when you want to switch or change something.',
    'Use the button for the AC only when you want to switch or change something.',
    'That is the temperature now, not the answer to a question about later.',
    'The name of the page that has it is Room.',
    'The weather outside is calculated by a weather model and not measured.',
    'Rain is never certain, so it might be raining outside.',
    'If it looks different outside, you are right about the sky and the temperature.',
  ])('a good answer is not a leak: "%s"', (text) => {
    expect(leaks(text)).toBe(false)
  })

  test('every seventh run of the prompt is one, and a normal answer is none', () => {
    const lines = SYSTEM_PROMPT.split('\n').filter((line) => line.split(' ').length > 12)
    expect(lines.length).toBeGreaterThan(5)
    for (const line of lines) expect(leaks(line)).toBe(true)
    expect(leaks('Saya cuma bisa bantu soal kamar ini, AC, perkiraan suhu, dan cuaca di luar.')).toBe(false)
    expect(leaks('I can help with the room, the AC, the forecast, and the weather.')).toBe(false)
  })
})

describe('plain text', () => {
  test.each([
    '**Panas** banget.',
    '# Suhu',
    '- panas\n- lembap',
    '1. buka halaman Kamar',
    '> kutipan',
    '`kode`',
    '[klik](x)',
    'Buka https://contoh.example/x',
    'Buka www.contoh.example',
    'Cek contoh.com ya',
    'Halo <img src=x onerror=alert(1)>',
    'Halo &lt;b&gt;',
    'Panas 🔥',
    'x'.repeat(301),
    '',
    '   ',
  ])('%j cannot be used, so the next model is asked', (text) => {
    expect(check(text)).toBeNull()
  })

  test.each([
    'not json',
    '{"text":"x"}',
    '{"text":"x","card":"button"}',
    '{"text":5,"card":"none"}',
    '```json\n{"text":"x","card":"none"}\n```',
  ])('the answer %j is not the schema', (raw) => {
    expect(checkAnswer(raw, SENT, '')).toBeNull()
  })

  test('a good answer comes through in one line, with a card', () => {
    expect(check('  Sekarang\n28,4 °C.  ')).toEqual({ code: 'ok', text: 'Sekarang 28,4 °C.', card: 'room' })
    expect(check('x'.repeat(300))).toMatchObject({ code: 'ok' })
  })
})
