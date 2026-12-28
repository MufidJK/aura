// The assistant can read the room and nothing more. These tests follow every import.

import { existsSync, readdirSync, readFileSync } from 'node:fs'
import { dirname, join, relative, resolve } from 'node:path'
import { describe, expect, test } from 'vitest'

const root = join(import.meta.dirname, '..')
const tree = (folder: string) =>
  readdirSync(join(root, folder), { recursive: true, encoding: 'utf8' })
    .filter((name) => /\.tsx?$/.test(name) && !name.includes('.test.'))
    .map((name) => join(root, folder, name))

/** What a file needs when it runs: `import type` is gone by then. */
function imports(file: string): string[] {
  const source = readFileSync(file, 'utf8')
  const found = source.matchAll(/^\s*(?:import|export)(?!\s+type\b)[\s\S]*?\bfrom\s+'([^']+)'|^\s*import\s+'([^']+)'|\bimport\(\s*'([^']+)'/gm)
  return [...found].map((match) => (match[1] ?? match[2] ?? match[3])!)
}

/** Every file of the project and every package that the entries reach. */
function reach(entries: string[]) {
  const files = new Set<string>()
  const packages = new Set<string>()
  const waiting = [...entries]
  while (waiting.length > 0) {
    const file = waiting.pop()!
    const name = relative(root, file).replaceAll('\\', '/')
    if (files.has(name)) continue
    files.add(name)
    for (const given of imports(file)) {
      if (given.startsWith('.')) waiting.push(resolve(dirname(file), given))
      else if (given.startsWith('@/')) waiting.push(join(root, 'src', given.slice(2)))
      else packages.add(given)
    }
  }
  return { files: [...files].filter((name) => existsSync(join(root, name))), packages: [...packages] }
}

const SERVER = [...tree('api'), ...tree('server')]
const PAGE = [...tree('src/ask'), ...tree('src/components/ask'), join(root, 'src/screens/ask.tsx')]
/** The session holds the login and the transport, and they are the only ways to the device. */
const CAN_ACT = /^src\/(?:session|connection|native)\/|^src\/contract\/outgoing\.ts$/

describe('the code of the assistant', () => {
  test.each([
    ['of the server', SERVER],
    ['of the page', PAGE],
  ])('%s reaches no session, no transport, and no command', (_name, entries) => {
    const { files, packages } = reach(entries)
    expect(files.length).toBeGreaterThan(5)
    expect(files.filter((file) => CAN_ACT.test(file))).toEqual([])
    expect(packages.filter((name) => /mqtt|capacitor/.test(name))).toEqual([])
    for (const file of files) expect(readFileSync(join(root, file), 'utf8')).not.toMatch(/\bpublish\(|\.ac\(\s*['"]/)
  })

  test('the server has no package of its own, and nothing of the tools: no fake model on Vercel', () => {
    const { files, packages } = reach(SERVER)
    expect(files.filter((file) => file.startsWith('tools/'))).toEqual([])
    expect(packages.sort()).toEqual(['node:crypto', 'zod'])
  })

  test('the functions of Vercel do not use the alias "@/", which they cannot follow', () => {
    for (const file of reach(SERVER).files) expect(readFileSync(join(root, file), 'utf8')).not.toContain("from '@/")
  })

  test('no setting of the server has a name that a build puts into the page', () => {
    for (const file of [...SERVER, ...PAGE]) expect(readFileSync(file, 'utf8')).not.toMatch(/VITE_[A-Z_]*(?:KEY|CODE|GEMINI|GROQ|ASK)/)
  })

  test('nothing of an answer is ever HTML', () => {
    for (const file of PAGE) expect(readFileSync(file, 'utf8')).not.toMatch(/dangerouslySetInnerHTML|innerHTML|markdown-/)
  })
})
