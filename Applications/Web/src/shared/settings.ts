import { TaskPriority } from "./types";

// Preferences for this browser, edited in the Settings dialog and kept in localStorage.
export interface Settings {
    theme: "system" | "light" | "dark";
    openOnLaunch: "first" | "last"; // which project is selected when the dashboard loads
    defaultPriority: TaskPriority;  // priority of newly added tasks
    confirmDelete: boolean;
}

const DEFAULTS: Settings = {
    theme: "system",
    openOnLaunch: "first",
    defaultPriority: TaskPriority.Medium,
    confirmDelete: true,
};

const SETTINGS_KEY = "forge.settings";
const lastProjectKey = (userId: number) => `forge.lastProject.${userId}`;

// Storage can be unavailable (private mode etc.): settings then fall back to the defaults.
function read(key: string): string | null {
    try {
        return localStorage.getItem(key);
    } catch {
        return null;
    }
}

function write(key: string, value: string) {
    try {
        localStorage.setItem(key, value);
    } catch {
        // Not saved; nothing useful to do about it.
    }
}

export function loadSettings(): Settings {
    try {
        return { ...DEFAULTS, ...JSON.parse(read(SETTINGS_KEY) ?? "{}") };
    } catch {
        return DEFAULTS;
    }
}

// theme.css does the rest: "system" leaves the choice to the operating system.
export function applyTheme(theme: Settings["theme"]) {
    document.documentElement.dataset.theme = theme;
}

export function saveSettings(settings: Settings) {
    write(SETTINGS_KEY, JSON.stringify(settings));
    applyTheme(settings.theme);
}

export function loadLastProject(userId: number): number | null {
    const id = Number(read(lastProjectKey(userId)));
    return id > 0 ? id : null;
}

export function saveLastProject(userId: number, projectId: number) {
    write(lastProjectKey(userId), String(projectId));
}

// True if the delete should go ahead.
export function confirmDelete(message: string): boolean {
    return !loadSettings().confirmDelete || window.confirm(message);
}
