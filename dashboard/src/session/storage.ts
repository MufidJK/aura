import { z } from '../zod.ts'

export interface Login {
  email: string
  password: string
}

type KeyValueStore = Pick<Storage, 'getItem' | 'setItem' | 'removeItem'>

/** Functions, because reading `window.localStorage` itself throws when storage is blocked. */
export interface LoginStores {
  tab: () => KeyValueStore
  device: () => KeyValueStore
}

const KEY = 'aura.login'

const loginSchema = z.object({
  email: z.string().min(1).max(320),
  password: z.string().min(1).max(1024),
})

function readFrom(open: () => KeyValueStore): Login | null {
  try {
    const store = open()
    const text = store.getItem(KEY)
    if (text === null) return null
    try {
      return loginSchema.parse(JSON.parse(text))
    } catch {
      store.removeItem(KEY)
      return null
    }
  } catch {
    return null
  }
}

function removeFrom(open: () => KeyValueStore): void {
  try {
    open().removeItem(KEY)
  } catch {
    // Blocked storage holds nothing of ours.
  }
}

export function loadLogin(stores: LoginStores): Login | null {
  return readFrom(stores.tab) ?? readFrom(stores.device)
}

export function saveLogin(stores: LoginStores, login: Login, remember: boolean): void {
  clearLogin(stores)
  try {
    const store = remember ? stores.device() : stores.tab()
    store.setItem(KEY, JSON.stringify({ email: login.email, password: login.password }))
  } catch {
    // Without storage the login still works until the page is closed.
  }
}

export function clearLogin(stores: LoginStores): void {
  removeFrom(stores.tab)
  removeFrom(stores.device)
}
