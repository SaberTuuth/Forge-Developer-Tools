import "./forgeheader.css";
import type{ User } from "./types";

function ForgeHeader({ user, onLogout }: { user: User; onLogout: () => void }) {
    return (
       <header className="forge-header">
    <div className="forge-header-left">
        <img src="/forge-mark.svg" alt="Forge logo" className="header-logo" />
    </div>

    <h1 className="forge-header-center">Forge Developer Tool</h1>

    <div className="forge-header-right">
        <button type="button" className="user-button" aria-label="Account menu" popoverTarget="account-menu">
            {user.displayName[0]?.toUpperCase() ?? '?'}
        </button>
        <div id="account-menu" popover="auto" className="account-menu">
  <p>{user.displayName}</p>
  <button type="button" onClick={onLogout}>Log out</button>
</div>
    </div>
</header>
    )
}
export default ForgeHeader