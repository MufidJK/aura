// A question in the terminal, for the login of the room recorder. A password is never shown.
import { emitKeypressEvents } from 'node:readline'

export type TerminalInput = NodeJS.ReadableStream & { isTTY?: boolean; setRawMode?: (raw: boolean) => unknown }

interface Key {
  name?: string
  ctrl?: boolean
  meta?: boolean
}

/** The answer to a question. It fails without a terminal, and with "stopped" on Ctrl+C. */
export function ask(
  input: TerminalInput,
  output: { write: (text: string) => unknown },
  question: string,
  hidden = false,
): Promise<string> {
  return new Promise((resolve, reject) => {
    // Only a terminal can be told not to show what is typed.
    if (!input.isTTY || !input.setRawMode) return reject(new Error('This needs a terminal that can hide the password.'))

    let answer = ''
    const finish = (stopped: boolean) => {
      input.removeListener('keypress', press)
      input.setRawMode?.(false)
      input.pause()
      output.write('\n')
      if (stopped) reject(new Error('stopped'))
      else resolve(answer)
    }
    const press = (character: string | undefined, key: Key | undefined) => {
      if (key?.ctrl && key.name === 'c') return finish(true)
      // Every answer is needed, so an empty one is not taken.
      if (key?.name === 'return' || key?.name === 'enter') return answer === '' ? undefined : finish(false)
      if (key?.name === 'backspace') {
        if (answer && !hidden) output.write('\b \b')
        answer = answer.slice(0, -1)
        return
      }
      if (!character || key?.ctrl || key?.meta || character < ' ') return
      answer += character
      if (!hidden) output.write(character)
    }

    emitKeypressEvents(input)
    input.setRawMode(true)
    output.write(question)
    input.on('keypress', press)
    input.resume()
  })
}
