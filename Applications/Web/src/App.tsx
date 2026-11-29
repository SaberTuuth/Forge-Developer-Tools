import { useEffect, useState } from 'react'
import { api } from './api'
import LoginPage from './login.tsx'
import type { User } from './types'
import Sidebar from './sidebar.tsx'

function App() {
  //const [user, setUser] = useState<User | null>(null)
  // Only show "checking" when there's a saved token to check.
  //const [checking, setChecking] = useState(api.hasToken())

  // Restore the session from a saved token (e.g. after a page reload).
  //useEffect(() => {
    //if (!api.hasToken()) return
   // api
   ////   .me()
   //   .then(setUser)
    //  .catch(() => api.logout().catch(() => {})) // stale token (server restarted): forget it
    //  .finally(() => setChecking(false))
 // }, [])

  //if (checking) {
   // return <p>Loading…</p>
//  }

 // if (!user) {
 //   return <LoginPage onLoggedIn={setUser} />
 // }

 return (
  <Sidebar></Sidebar>
 )
}
export default App
