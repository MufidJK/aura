import { useEffect, useSyncExternalStore } from 'react'
import { LoginScreen } from './screens/login.tsx'
import { RoomScreen } from './screens/room.tsx'
import type { Session } from './session/session.ts'
import { useNow } from './use-now.ts'

export function App({ session, deviceId }: { session: Session; deviceId: string }) {
  const snapshot = useSyncExternalStore(session.subscribe, session.getSnapshot)
  const now = useNow()

  useEffect(() => {
    session.start()
    return () => session.stop()
  }, [session])

  switch (snapshot.screen) {
    case 'starting':
      return null
    case 'login':
      return <LoginScreen busy={snapshot.busy} error={snapshot.error} onLogin={session.login} />
    case 'room':
      return (
        <RoomScreen
          deviceId={deviceId}
          connection={snapshot.connection}
          connectedAt={snapshot.connectedAt}
          device={snapshot.device}
          now={now}
          onLogout={session.logout}
        />
      )
  }
}
