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
    expect(sent).toEqual({ temperatures: [], percents: [] })
    expect(inventsNumber('Sekarang 28,4 °C.', sent, '')).toBe(true)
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
