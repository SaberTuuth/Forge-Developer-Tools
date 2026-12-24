import { useEffect, useRef, useState } from "react";
import { api, ApiError } from "../shared/api";
import type { User } from "../shared/types";

interface AccountDialogProps {
    user: User;                        // the logged-in user
    onSaved: (user: User) => void;
    onClose: () => void;
}

function AccountDialog({ user, onSaved, onClose }: AccountDialogProps) {
    const dialogRef = useRef<HTMLDialogElement>(null);
    const [displayName, setDisplayName] = useState(user.displayName);
    const [saving, setSaving] = useState(false);
    const [error, setError] = useState<string | null>(null);

    useEffect(() => {
        const dialog = dialogRef.current;
        if (dialog && !dialog.open) dialog.showModal();
    }, []);

    async function handleSubmit(e: React.FormEvent) {
        e.preventDefault();
        if (!displayName.trim()) return;
        setSaving(true);
        setError(null);
        try {
            onSaved(await api.updateDisplayName(displayName.trim()));
            onClose();
        } catch (err) {
            setError(err instanceof ApiError ? err.message : "Could not save your account.");
            setSaving(false);
        }
    }

    return (
        <dialog
            ref={dialogRef}
            className="project-dialog"
            onClose={onClose}   // fires on Esc too, keeping parent state in sync
            onClick={(e) => { if (e.target === dialogRef.current) onClose(); }}   // backdrop click
        >
            <form onSubmit={handleSubmit}>
                <h2>Account</h2>

                <label>
                    Display name
                    <input
                        value={displayName}
                        maxLength={100}
                        required
                        onChange={(e) => setDisplayName(e.target.value)}
                    />
                </label>

                <label>
                    Username
                    <input value={user.username} readOnly />
                </label>

                <label>
                    Email
                    <input value={user.email ?? ""} readOnly />
                </label>

                {error && <p role="alert" style={{ color: "var(--error)" }}>{error}</p>}

                <div className="project-dialog-actions">
                    <button type="button" onClick={onClose}>Cancel</button>
                    <button type="submit" className="primary" disabled={saving || !displayName.trim()}>Save</button>
                </div>
            </form>
        </dialog>
    );
}

export default AccountDialog;
