import { useEffect, useRef, useState } from "react";
import { loadSettings, saveSettings, type Settings } from "../shared/settings";
import { TaskPriority } from "../shared/types";

function SettingsDialog({ onClose }: { onClose: () => void }) {
    const dialogRef = useRef<HTMLDialogElement>(null);
    const [settings, setSettings] = useState(loadSettings);

    useEffect(() => {
        const dialog = dialogRef.current;
        if (dialog && !dialog.open) dialog.showModal();
    }, []);

    // Each change is saved and applied straight away, so there is no Save button.
    function update(changes: Partial<Settings>) {
        const next = { ...settings, ...changes };
        setSettings(next);
        saveSettings(next);
    }

    return (
        <dialog
            ref={dialogRef}
            className="project-dialog"
            onClose={onClose}   // fires on Esc too, keeping parent state in sync
            onClick={(e) => { if (e.target === dialogRef.current) onClose(); }}   // backdrop click
        >
            <form method="dialog">
                <h2>Settings</h2>

                <label>
                    Theme
                    <select value={settings.theme} onChange={(e) => update({ theme: e.target.value as Settings["theme"] })}>
                        <option value="system">System</option>
                        <option value="light">Light</option>
                        <option value="dark">Dark</option>
                    </select>
                </label>

                <label>
                    Open on launch
                    <select value={settings.openOnLaunch} onChange={(e) => update({ openOnLaunch: e.target.value as Settings["openOnLaunch"] })}>
                        <option value="first">First project</option>
                        <option value="last">Last project I had open</option>
                    </select>
                </label>

                <label>
                    Default priority for new tasks
                    <select value={settings.defaultPriority} onChange={(e) => update({ defaultPriority: Number(e.target.value) as TaskPriority })}>
                        {Object.entries(TaskPriority).map(([name, value]) => (
                            <option key={value} value={value}>{name}</option>
                        ))}
                    </select>
                </label>

                <label className="settings-check">
                    <input
                        type="checkbox"
                        checked={settings.confirmDelete}
                        onChange={(e) => update({ confirmDelete: e.target.checked })}
                    />
                    Confirm before deleting
                </label>

                <div className="project-dialog-actions">
                    <button type="button" onClick={onClose}>Close</button>
                </div>
            </form>
        </dialog>
    );
}

export default SettingsDialog;
