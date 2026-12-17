import "./forgeheader.css";
import type{ User } from "./types";

function ForgeHeader({ user }: { user: User }) {

    return (
       <header className="forge-header">
    <div className="forge-header-left">
        <img src="/forge-mark.svg" alt="Forge logo" className="header-logo" />
    </div>

    <h1 className="forge-header-center">Forge Developer Tool</h1>

    <div className="forge-header-right">
        <button type="button" className="user-button" aria-label="Account menu">
            {user.displayName[0]?.toUpperCase() ?? '?'}
        </button>
    </div>
</header>
    )
}
export default ForgeHeader