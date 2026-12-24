import { useEffect, useState } from "react";
import { api, ApiError } from "../shared/api";
import Sidebar from "../projects/sidebar";
import TaskPage from "../tasks/taskpage";
import type { User, Project } from "../shared/types";
import Forgeheader from "./forgeheader";
import ProjectOptionsDialog from "../projects/projectoptionsdialog";
import { confirmDelete, loadLastProject, loadSettings, saveLastProject } from "../shared/settings";

interface DashboardProps {
    user: User
    onUserChange: (user: User) => void
    onLogout: () => void
}

// Owns which project is selected, so the sidebar (which changes it) and the
// task board (which shows its tasks) stay in sync. Projects come from GET /api/projects.
function Dashboard({ user, onUserChange, onLogout }: DashboardProps) {
    const [projects, setProjects] = useState<Project[]>([]);
    const [selectedId, setSelectedId] = useState<number | null>(null);
    const [error, setError] = useState<string | null>(null);
    const [optionsId, setOptionsId] = useState<number | null>(null);
    


    useEffect(() => {
        api.getProjects()
            .then((loaded) => {
                setProjects(loaded);
                const last = loadSettings().openOnLaunch === "last" ? loadLastProject(user.id) : null;
                setSelectedId((loaded.find((p) => p.id === last) ?? loaded[0])?.id ?? null);
            })
            .catch((err) => setError(err instanceof ApiError ? err.message : "Could not load projects."));
    }, [user.id]);

    // Remembered for the "Open on launch" setting.
    useEffect(() => {
        if (selectedId !== null) saveLastProject(user.id, selectedId);
    }, [user.id, selectedId]);

    async function createProject(name: string) {
        setError(null);
        try {
            const project = await api.createProject(name, "");
            setProjects((current) => [...current, project]);
            setSelectedId(project.id); // open the new (empty) project right away
        } catch (err) {
            setError(err instanceof ApiError ? err.message : "Could not create project.");
        }
    }

    async function saveProject(id: number, name: string, description: string) {
        setError(null);
        try {
            const updated = await api.updateProject(id, name, description);
            setProjects((current) => current.map((p) => (p.id === id ? updated : p)));
        } catch (err) {
            setError(err instanceof ApiError ? err.message : "Could not save project.");
        }
    }

    async function deleteProject() {
        setError(null);
        if (!optionsId) return;
        const name = projects.find((p) => p.id === optionsId)?.name ?? "this project";
        if (!confirmDelete(`Delete the project "${name}"? This cannot be undone.`)) return;
        try {
            await api.deleteProject(optionsId);
            setProjects((current) => current.filter((p) => p.id !== optionsId));
            if (selectedId === optionsId) setSelectedId(null);
            setOptionsId(null);
        } catch (err) {
            setError(err instanceof ApiError ? err.message : "Could not delete project.");
        }
    }

    function updateMembers(projectId: number, memberIds: number[]) {
        setProjects((current) => current.map((p) => (p.id === projectId ? { ...p, memberIds } : p)));
    }

    // The current user left a project: it's no longer theirs to see.
    function leftProject(projectId: number) {
        setProjects((current) => current.filter((p) => p.id !== projectId));
        if (selectedId === projectId) setSelectedId(null);
        setOptionsId(null);
    }

    const optionsProject = projects.find((p) => p.id === optionsId) ?? null;
    const selected = projects.find((p) => p.id === selectedId) ?? null;

    return (
        <div className="dashboard">            
        <Forgeheader user={user} onUserChange={onUserChange} onLogout={onLogout}></Forgeheader>
        <div className="app-layout">
            <Sidebar
                projects={projects}
                selectedId={selectedId}
                onSelect={setSelectedId}
                onCreate={createProject}
                onOptions={setOptionsId}
            />
            <ProjectOptionsDialog
                project={optionsProject}
                user={user}
                onClose={() => setOptionsId(null)}
                onSave={saveProject}
                onDelete={deleteProject}
                onMembersChange={updateMembers}
                onLeft={leftProject}
            />
            {error && <p role="alert" style={{ color: "var(--error)" }}>{error}</p>}
            <TaskPage project={selected} />
        </div>
        </div>
    );
}
export default Dashboard;
