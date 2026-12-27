import { z } from 'zod'

// zod's compiled mode uses `new Function`, which our Content-Security-Policy forbids. Import zod
// only from here: this must run before the first schema is made.
z.config({ jitless: true })

export { z }
