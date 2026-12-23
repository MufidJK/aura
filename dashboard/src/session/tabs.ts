/** Tells the other tabs of this browser about a logout. Nothing about the login goes with it. */
export interface Tabs {
  tellLogout: () => void
  /** Returns a function that ends the listening. */
  onLogout: (listener: () => void) => () => void
}

const CHANNEL = 'aura.session'
const LOGOUT = 'logout'

export function createTabs(): Tabs {
  // A channel does not hear itself, so one for both directions leaves out the own tab.
  let channel: InstanceType<typeof BroadcastChannel> | null = null
  return {
    tellLogout: () => channel?.postMessage(LOGOUT),
    onLogout(listener) {
      if (typeof BroadcastChannel === 'undefined') return () => {}
      const own = new BroadcastChannel(CHANNEL)
      own.addEventListener('message', (event) => {
        if ('data' in event && event.data === LOGOUT) listener()
      })
      channel = own
      return () => {
        own.close()
        if (channel === own) channel = null
      }
    },
  }
}
