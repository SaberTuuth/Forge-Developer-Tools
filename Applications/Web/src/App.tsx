import { useEffect, useState } from 'react'
import { api } from './shared/api'
import Dashboard from './layout/dashboard'
import LoginPage from './auth/login'
import type { User } from './shared/types'



// Projects belong to users, so the dashboard only shows once someone is logged in.
function App() {
  const [user, setUser] = useState<User | null>(null)
  const [checking, setChecking] = useState(api.hasToken())
  
async function handleLogout() {
  await api.logout()
  setUser(null)
}
  // A token saved from a previous visit: ask the server who it belongs to.
  useEffect(() => {
    if (!api.hasToken()) return
    api.me()
      .then(setUser)
      .catch(() => api.logout()) // expired (server restarted) — fall back to the login page
      .finally(() => setChecking(false))
  }, [])

  if (checking) return <p>Loading…</p>
  if (!user) return <LoginPage onLoggedIn={setUser} />
return <Dashboard user={user} onUserChange={setUser} onLogout={handleLogout} />}
export default App
