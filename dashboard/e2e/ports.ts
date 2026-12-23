// Not the ports of `npm run dev`, `dev:broker`, or `serve:lan`, so all of them can run together.
// Each worker has its own page and its own broker: these ports plus the number of the worker.
export const WORKERS = 4
export const PAGE_PORT = 14173
export const BROKER_PORT = 19001
