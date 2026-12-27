/** Browsers calculate this only on https and on the same computer, not on http://<ip>. */
export const canProve = (): boolean => globalThis.crypto?.subtle !== undefined

/**
 * Proves that somebody knows the update password, without sending it (OTA.md section 4). The text
 * is the same as in firmware/lib/aura_ota/ota_proof.cpp.
 */
export async function proofOf(password: string, deviceId: string, version: string, commandId: string): Promise<string> {
  const bytes = new TextEncoder()
  const algorithm = { name: 'HMAC', hash: 'SHA-256' }
  const key = await crypto.subtle.importKey('raw', bytes.encode(password), algorithm, false, ['sign'])
  const text = ['aura-ota', deviceId, version, commandId].join('\n')
  const mac = await crypto.subtle.sign('HMAC', key, bytes.encode(text))
  return Array.from(new Uint8Array(mac), (byte) => byte.toString(16).padStart(2, '0')).join('')
}
