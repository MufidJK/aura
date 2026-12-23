import { cleanup, render, screen } from '@testing-library/react'
import userEvent from '@testing-library/user-event'
import { afterEach, expect, test, vi } from 'vitest'
import type { LoginError } from '../session/session.ts'
import { LoginScreen } from './login.tsx'

afterEach(cleanup)

function show({ busy = false, error = null as LoginError | null } = {}) {
  const onLogin = vi.fn()
  render(<LoginScreen busy={busy} error={error} onLogin={onLogin} />)
  return { onLogin, user: userEvent.setup() }
}
const email = () => screen.getByLabelText<HTMLInputElement>('Email')
const password = () => screen.getByLabelText<HTMLInputElement>('Kata sandi AURA')

test('fields that password managers know', () => {
  show()
  expect(email().autocomplete).toBe('username')
  expect(password().autocomplete).toBe('current-password')
  expect(password().type).toBe('password')
  expect(screen.getByRole('checkbox', { name: 'Ingat perangkat ini' }).getAttribute('aria-checked')).toBe('false')
})

test('sends what was typed, by keyboard only, and does not remember by default', async () => {
  const { onLogin, user } = show()
  await user.click(email())
  await user.keyboard(' member@example.com {Tab} example only {Enter}')
  expect(onLogin).toHaveBeenCalledExactlyOnceWith(
    { email: 'member@example.com', password: ' example only ' },
    false,
  )
})

test('the checkbox works from the keyboard', async () => {
  const { onLogin, user } = show()
  await user.type(email(), 'member@example.com')
  await user.type(password(), 'x')
  await user.keyboard('{Tab} {Tab}{Enter}')
  expect(onLogin).toHaveBeenCalledExactlyOnceWith({ email: 'member@example.com', password: 'x' }, true)
})

test('an empty field is named and gets the focus', async () => {
  const { onLogin, user } = show()
  await user.type(email(), 'member@example.com{Enter}')
  expect(onLogin).not.toHaveBeenCalled()
  expect(screen.getByRole('alert').textContent).toBe('Isi email dan kata sandi dulu.')
  expect(document.activeElement).toBe(password())
})

test.each([
  ['refused', /^Email atau kata sandi salah\./],
  ['unreachable', /^Broker tidak bisa dihubungi\. Cek apakah laptop dan HP ada di WiFi yang sama\./],
  ['address', /^Alamat broker tidak diizinkan/],
] as const)('%s has its own message', (error, message) => {
  show({ error })
  expect(screen.getByRole('alert').textContent).toMatch(message)
})

test('while busy it says so and cannot be sent twice', async () => {
  const { onLogin, user } = show({ busy: true })
  await user.type(email(), 'member@example.com')
  await user.type(password(), 'x{Enter}')
  await user.click(screen.getByRole('button', { name: 'Menghubungkan' }))
  expect(onLogin).not.toHaveBeenCalled()
})

test('the password is only in its field', async () => {
  const { user } = show()
  await user.type(password(), 'example-only')
  expect(document.documentElement.outerHTML).not.toContain('example-only')
})
