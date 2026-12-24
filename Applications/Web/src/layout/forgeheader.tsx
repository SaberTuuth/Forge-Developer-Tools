import "./forgeheader.css";
import { useState } from "react";
import type{ User } from "../shared/types";
import AccountDialog from "../account/accountdialog";
import SettingsDialog from "../account/settingsdialog";

interface ForgeHeaderProps {
    user: User;
    onUserChange: (user: User) => void;
    onLogout: () => void;
}

function ForgeHeader({ user, onUserChange, onLogout }: ForgeHeaderProps) {
    // Dialogs are only rendered while open, so their forms start fresh each time.
    const [openDialog, setOpenDialog] = useState<"account" | "settings" | null>(null);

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
  <button type="button" popoverTarget="account-menu" popoverTargetAction="hide" onClick={() => setOpenDialog("account")}>Account</button>
  <button type="button" popoverTarget="account-menu" popoverTargetAction="hide" onClick={() => setOpenDialog("settings")}>Settings</button>
  <button type="button" onClick={onLogout}>Log out</button>
</div>
    </div>
    {openDialog === "account" && (
        <AccountDialog user={user} onSaved={onUserChange} onClose={() => setOpenDialog(null)} />
    )}
    {openDialog === "settings" && <SettingsDialog onClose={() => setOpenDialog(null)} />}
</header>
    )
}
export default ForgeHeader