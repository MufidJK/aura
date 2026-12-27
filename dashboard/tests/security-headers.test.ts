import { expect, test } from 'vitest'
import { securityHeaders } from '../tools/security-headers.ts'

const directive = (brokerUrl: string | undefined, name: string) =>
  securityHeaders(brokerUrl)['Content-Security-Policy']
    ?.split('; ')
    .find((part) => part.startsWith(`${name} `))

test('without an address, any host may be the broker, but only on port 9001', () => {
  expect(directive(undefined, 'connect-src')).toBe("connect-src 'self' https://api.github.com ws://*:9001")
  expect(directive('  ', 'connect-src')).toBe("connect-src 'self' https://api.github.com ws://*:9001")
})

test('with an address, only that broker is allowed', () => {
  expect(directive('wss://broker.example.com:8084/mqtt', 'connect-src')).toBe(
    "connect-src 'self' https://api.github.com wss://broker.example.com:8084",
  )
})

test('a broken address cannot add a directive', () => {
  expect(directive("x; script-src 'unsafe-eval'", 'connect-src')).toBe("connect-src 'self' https://api.github.com")
  expect(directive("x; script-src 'unsafe-eval'", 'script-src')).toBe("script-src 'self'")
})
