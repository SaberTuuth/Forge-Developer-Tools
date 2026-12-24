import { useEffect, useState } from "react";
import { api, ApiError } from "../shared/api";
import type { Project, User } from "../shared/types";

interface ProjectMembersProps {
    project: Project;
    currentUser: User;
    onMembersChange: (projectId: number, memberIds: number[]) => void;
    onLeft: (projectId: number) => void;   // the current user left the project
}

// Member list for the project options dialog. The owner can add members by username and remove
// them; everyone else can only leave. Changes are saved straight away.
function ProjectMembers({ project, currentUser, onMembersChange, onLeft }: ProjectMembersProps) {
    const [members, setMembers] = useState<User[]>([]);
    const [username, setUsername] = useState("");
    const [error, setError] = useState<string | null>(null);
    const [busy, setBusy] = useState(false);
    const isOwner = project.ownerId === currentUser.id;

    useEffect(() => {
        let cancelled = false;
        setUsername("");
        setError(null);
        api.getMembers(project.id)
            .then((list) => { if (!cancelled) setMembers(list); })
            .catch((err) => { if (!cancelled) setError(err instanceof ApiError ? err.message : "Could not load members."); });
        return () => { cancelled = true; };
    }, [project.id]);

    async function add() {
        const name = username.trim();
        if (!name || busy) return;
        setError(null);
        setBusy(true);
        try {
            const added = await api.addMember(project.id, name);
            setMembers((current) => [...current, added]);
            onMembersChange(project.id, [...project.memberIds, added.id]);
            setUsername("");
        } catch (err) {
            setError(err instanceof ApiError ? err.message : "Could not add the member.");
        } finally {
            setBusy(false);
        }
    }

    async function remove(member: User) {
        setError(null);
        try {
            await api.removeMember(project.id, member.id);
            if (member.id === currentUser.id) {
                onLeft(project.id);
                return;
            }
            setMembers((current) => current.filter((m) => m.id !== member.id));
            onMembersChange(project.id, project.memberIds.filter((id) => id !== member.id));
        } catch (err) {
            setError(err instanceof ApiError ? err.message : "Could not remove the member.");
        }
    }

    return (
        <section className="project-members">
            <h3>Members <span className="pm-count">{members.length}</span></h3>

            <ul className="pm-list">
                {members.map((m) => (
                    <li key={m.id}>
                        <span className="pm-avatar" aria-hidden="true">{m.displayName[0]?.toUpperCase() ?? "?"}</span>
                        <span className="pm-name">
                            {m.displayName}
                            {m.id === currentUser.id && <span className="pm-tag"> (you)</span>}
                        </span>
                        {m.id === project.ownerId
                            ? <span className="pm-tag">Owner</span>
                            : (isOwner || m.id === currentUser.id) && (
                                <button type="button" onClick={() => remove(m)}>
                                    {m.id === currentUser.id ? "Leave project" : "Remove"}
                                </button>
                            )}
                    </li>
                ))}
            </ul>

            {isOwner && (
                <div className="pm-add">
                    <input
                        type="text"
                        placeholder="Add a member by username"
                        aria-label="Username to add"
                        value={username}
                        onChange={(e) => setUsername(e.target.value)}
                        onKeyDown={(e) => { if (e.key === "Enter") { e.preventDefault(); void add(); } }}
                    />
                    <button type="button" disabled={!username.trim() || busy} onClick={add}>Add</button>
                </div>
            )}

            {error && <p className="pm-error" role="alert">{error}</p>}
        </section>
    );
}

export default ProjectMembers;
