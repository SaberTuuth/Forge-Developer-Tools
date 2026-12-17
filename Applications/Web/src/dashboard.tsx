import { useEffect, useState } from "react";
import { api, ApiError } from "./api";
import Sidebar from "./sidebar";
import TaskPage from "./taskpage";
import type { User, Project, Task } from "./types";
import Forgeheader from "./forgeheader";
import ProjectOptionsDialog from "./projectoptionsdialog";

interface DashboardProps {
    user: User
    tasks: Task; // all tasks across all projects, for the "My Tasks" view
}

// Owns which project is selected, so the sidebar (which changes it) and the
// task board (which shows its tasks) stay in sync. Projects come from GET /api/projects.
function Dashboard({ user }: DashboardProps) {
    const [projects, setProjects] = useState<Project[]>([]);
    const [selectedId, setSelectedId] = useState<number | null>(null);
    const [error, setError] = useState<string | null>(null);
    const [optionsId, setOptionsId] = useState<number | null>(null);
    


    useEffect(() => {
        api.getProjects()
            .then((loaded) => {
                setProjects(loaded);
                setSelectedId(loaded[0]?.id ?? null);
            })
            .catch((err) => setError(err instanceof ApiError ? err.message : "Could not load projects."));
    }, []);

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
        try {
            await api.deleteProject(optionsId);
            setProjects((current) => current.filter((p) => p.id !== optionsId));
            if (selectedId === optionsId) setSelectedId(null);
            setOptionsId(null);
        } catch (err) {
            setError(err instanceof ApiError ? err.message : "Could not delete project.");
        }
    }

    const optionsProject = projects.find((p) => p.id === optionsId) ?? null;
    const selected = projects.find((p) => p.id === selectedId) ?? null;

    return (
        <div className="dasboard">            
        <Forgeheader user={user}></Forgeheader>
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
                onClose={() => setOptionsId(null)}
                onSave={saveProject}
                onDelete={deleteProject}
            />
            {error && <p role="alert" style={{ color: "crimson" }}>{error}</p>}
            <TaskPage project={selected} />
        </div>
        </div>
    );
}
export default Dashboard;
