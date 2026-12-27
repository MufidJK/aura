import { useEffect, useState, useSyncExternalStore } from 'react'
import { usePage } from './navigation.ts'
import { LoginScreen } from './screens/login.tsx'
import { SignedInScreen } from './screens/signed-in.tsx'
import type { Session } from './session/session.ts'
import { chooseTheme, loadTheme, type Theme } from './theme.ts'
import { useNow } from './use-now.ts'

export function App({ session, deviceId }: { session: Session; deviceId: string }) {
  const snapshot = useSyncExternalStore(session.subscribe, session.getSnapshot)
  const page = usePage()
  const now = useNow()
  // Here and not on the settings page, so the choice stays when storage is blocked.
  const [theme, setTheme] = useState(loadTheme)

  useEffect(() => {
    session.start()
    return () => session.stop()
  }, [session])

  const changeTheme = (next: Theme) => {
    chooseTheme(next)
    setTheme(next)
  }

  switch (snapshot.screen) {
    case 'starting':
      return null
    case 'login':
      return <LoginScreen busy={snapshot.busy} error={snapshot.error} onLogin={session.login} />
    case 'room':
      return (
        <SignedInScreen
          page={page}
          deviceId={deviceId}
          email={snapshot.email}
          connection={snapshot.connection}
          connectedAt={snapshot.connectedAt}
          device={snapshot.device}
          command={snapshot.command}
          settings={snapshot.settings}
          updateRequest={snapshot.updateRequest}
          radar={session.radar}
          radarRefused={snapshot.radarRefused}
          theme={theme}
          now={now}
          onAc={session.sendAc}
          onSetting={session.changeSetting}
          onUpdate={(version, password) => void session.startUpdate(version, password)}
          onTheme={changeTheme}
          onLogout={session.logout}
        />
      )
  }
}
