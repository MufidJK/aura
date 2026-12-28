import { useEffect, useState, useSyncExternalStore } from 'react'
import type { Chat } from './ask/chat.ts'
import { usePage } from './navigation.ts'
import { LoginScreen } from './screens/login.tsx'
import { SignedInScreen } from './screens/signed-in.tsx'
import type { Session } from './session/session.ts'
import { chooseLanguage, useLanguage } from './text/language.ts'
import { chooseTheme, loadTheme, type Theme } from './theme.ts'
import { useNow } from './use-now.ts'

export function App({ session, deviceId, chat }: { session: Session; deviceId: string; chat: Chat }) {
  const snapshot = useSyncExternalStore(session.subscribe, session.getSnapshot)
  const page = usePage()
  const now = useNow()
  // Everything below is drawn again when the language changes. A `memo` component asks for itself.
  const language = useLanguage()
  // Here and not on the settings page, so the choice stays when storage is blocked.
  const [theme, setTheme] = useState(loadTheme)

  useEffect(() => {
    session.start()
    return () => session.stop()
  }, [session])

  // Also after a logout in another tab, or when the broker refuses the login.
  useEffect(() => {
    if (snapshot.screen === 'login') chat.reset()
  }, [snapshot.screen, chat])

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
          chat={chat}
          radarRefused={snapshot.radarRefused}
          theme={theme}
          language={language}
          now={now}
          onAc={session.sendAc}
          onSetting={session.changeSetting}
          onUpdate={(version, password) => void session.startUpdate(version, password)}
          onTheme={changeTheme}
          onLanguage={chooseLanguage}
          onLogout={session.logout}
        />
      )
  }
}
