// Makes the key that signs the Android app: `npm run android:key -- <new folder>`.
// The folder gets the key and one text file for each secret of GitHub. See README.md, "Android app".
import { execFileSync } from 'node:child_process'
import { randomBytes } from 'node:crypto'
import { existsSync, mkdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs'
import { join, relative, resolve } from 'node:path'
import { pathToFileURL } from 'node:url'

const REPOSITORY = resolve(import.meta.dirname, '..', '..')
// Android compares only the key, never this date, so it is far away.
const VALID_DAYS = 100 * 365
const GIT_FOR_WINDOWS = ['usr', 'mingw64'].map((part) => `C:\\Program Files\\Git\\${part}\\bin\\openssl.exe`)

function findOpenssl(): string {
  return GIT_FOR_WINDOWS.find((path) => existsSync(path)) ?? 'openssl'
}

export function makeSigningKey(folder: string, openssl = findOpenssl()): void {
  const path = relative(REPOSITORY, folder)
  if (!path.startsWith('..') && resolve(path) !== path) throw new Error('Choose a folder outside the repository.')
  // A second key would replace the first one, and then no update fits the installed app.
  if (existsSync(folder)) throw new Error(`${folder} already exists. Choose a new folder.`)

  const password = randomBytes(24).toString('base64url')
  mkdirSync(folder, { recursive: true })
  // Our own settings file: OpenSSL does not find its own one on every laptop.
  writeFileSync(join(folder, 'openssl.cnf'), '[req]\ndistinguished_name = name\nprompt = no\n[name]\nCN = AURA\nO = BIPANG\n')
  const run = (...args: string[]) =>
    execFileSync(openssl, args, {
      cwd: folder,
      env: { ...process.env, OPENSSL_CONF: 'openssl.cnf', AURA_PASSWORD: password },
      stdio: ['ignore', 'ignore', 'pipe'],
    })
  try {
    run('req', '-x509', '-newkey', 'rsa:4096', '-sha256', '-days', String(VALID_DAYS), '-config', 'openssl.cnf',
      '-keyout', 'key.pem', '-passout', 'env:AURA_PASSWORD', '-out', 'cert.pem')
    run('pkcs12', '-export', '-name', 'aura', '-inkey', 'key.pem', '-passin', 'env:AURA_PASSWORD',
      '-in', 'cert.pem', '-out', 'aura.p12', '-passout', 'env:AURA_PASSWORD')
  } finally {
    for (const file of ['openssl.cnf', 'key.pem', 'cert.pem']) rmSync(join(folder, file), { force: true })
  }
  writeFileSync(join(folder, 'AURA_KEYSTORE_BASE64.txt'), readFileSync(join(folder, 'aura.p12')).toString('base64'))
  writeFileSync(join(folder, 'AURA_KEYSTORE_PASSWORD.txt'), password)
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
  const folder = process.argv[2]
  try {
    if (!folder) throw new Error('Name a new folder: npm run android:key -- C:\\aura-key')
    makeSigningKey(resolve(folder))
    console.log(`The key is in ${resolve(folder)}. Keep a private copy of this folder, and never put it in a chat or in Git.`)
  } catch (error) {
    console.error(error instanceof Error ? error.message : error)
    process.exitCode = 1
  }
}
