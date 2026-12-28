import { describe, expect, test } from 'vitest'
import { en } from './en.ts'
import { everyText, SHARED_WORDS, wordsInBoth } from './every-word.ts'
import { id } from './id.ts'

describe('the two languages', () => {
  const indonesian = everyText(id)
  const english = everyText(en)

  test('have the same texts, and none is empty', () => {
    expect([...english.keys()]).toEqual(expect.arrayContaining([...indonesian.keys()]))
    expect(english.size).toBe(indonesian.size)
    for (const [path, value] of [...indonesian, ...english]) {
      expect(value.trim(), path).not.toBe('')
      // A text that was called with the wrong kind of value would show it here.
      expect(value, path).not.toMatch(/undefined|NaN|\[object/)
    }
  })

  test('share only the words that are right in both', () => {
    expect(wordsInBoth().filter((word) => !SHARED_WORDS.includes(word))).toEqual([])
  })

  // DESIGN.md section 7.
  test('English has no exclamation mark and no em dash', () => {
    for (const [path, value] of english) expect(value, path).not.toMatch(/[!\u2014]/)
  })

  test('English counts one thing without the "s"', () => {
    expect(en.duration.hours(1)).toBe('1 hour')
    expect(en.duration.minutes(1)).toBe('1 minute')
    expect(en.duration.seconds(2)).toBe('2 seconds')
    expect(en.radar.setup.timeoutValue(1)).toBe('1 second')
    expect(en.events.autoOffAfter('1')).toContain('for 1 minute')
    expect(en.events.autoOffAfter('15')).toContain('for 15 minutes')
  })
})
