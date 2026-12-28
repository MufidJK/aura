/**
 * What a client sent, before it goes to a model: one line, in the normal form, without characters
 * that cannot be seen and without angle brackets, so it cannot close the block that holds it.
 */
export function clean(value: string): string {
  return value
    .normalize('NFKC')
    .replace(/\s+/g, ' ')
    .replace(/[\p{Cc}\p{Cf}\p{Cs}<>]/gu, '')
    .replace(/ {2,}/g, ' ')
    .trim()
}
