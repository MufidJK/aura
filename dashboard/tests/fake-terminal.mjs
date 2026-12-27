// For tests only, loaded with `node --import`: a command sees a terminal and is fed through a
// pipe. The line STOP is Ctrl+C.
import { PassThrough } from 'node:stream'

const pipe = process.stdin
const terminal = new PassThrough()
terminal.isTTY = true
terminal.setRawMode = () => terminal
pipe.on('data', (chunk) => (String(chunk) === 'STOP\n' ? process.emit('SIGINT') : terminal.write(chunk)))
Object.defineProperty(process, 'stdin', { get: () => terminal })
