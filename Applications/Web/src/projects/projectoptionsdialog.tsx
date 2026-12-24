import { useEffect, useRef, useState } from "react";
import ProjectMembers from "./projectmembers";
import type { Project, User } from "../shared/types";

interface ProjectOptionsDialogProps {
    project: Project | null;   // null = closed
    user: User;                // the logged-in user
    onClose: () => void;
    onSave: (id: number, name: string, description: string) => void;
    onDelete: () => void;
    onMembersChange: (projectId: number, memberIds: number[]) => void;
    onLeft: (projectId: number) => void;
}

// Modal form built on the native <dialog>: showModal() gives the backdrop,
// Esc-to-close and focus trapping for free.
function ProjectOptionsDialog({ project, user, onClose, onSave, onDelete, onMembersChange, onLeft }: ProjectOptionsDialogProps) {
    const dialogRef = useRef<HTMLDialogElement>(null);
    const [name, setName] = useState("");
    const [description, setDescription] = useState("");

    // Open/close the dialog and load the project's values into the form.
    useEffect(() => {
        const dialog = dialogRef.current;
        if (!dialog) return;
        if (project) {
            setName(project.name);
            setDescription(project.description);
            if (!dialog.open) dialog.showModal();
        } else if (dialog.open) {
            dialog.close();
        }
    }, [project]);

    function handleSubmit(e: React.FormEvent) {
        e.preventDefault();
        if (!project || !name.trim()) return;
        onSave(project.id, name.trim(), description.trim());
        onClose();
    }

    return (
        <dialog
            ref={dialogRef}
            className="project-dialog"
            onClose={onClose}   // fires on Esc too, keeping parent state in sync
            onClick={(e) => { if (e.target === dialogRef.current) onClose(); }}   // backdrop click
        >
            <form onSubmit={handleSubmit}>
                <h2>Project options</h2>

                <label>
                    Name
                    <input
                        value={name}
                        maxLength={100}
                        required
                        onChange={(e) => setName(e.target.value)}
                    />
                </label>

                <label>
                    Description
                    <textarea
                        value={description}
                        rows={4}
                        onChange={(e) => setDescription(e.target.value)}
                    />
                </label>

                    {project && (
                        <ProjectMembers
                            project={project}
                            currentUser={user}
                            onMembersChange={onMembersChange}
                            onLeft={onLeft}
                        />
                    )}
                    
                <div className="project-dialog-actions">
                    <button type="button" onClick={onClose}>Cancel</button>
                    <button type="submit" className="primary">Save</button>
                    {project?.ownerId === user.id && <button type="button" onClick={onDelete}>Delete</button>}
                </div>
            </form>

        </dialog>
    );
}

export default ProjectOptionsDialog;
