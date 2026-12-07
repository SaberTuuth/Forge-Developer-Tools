import ProjectCard from './projectcard.tsx'
import './sidebar.css'
import type { Project } from './types'

interface SidebarProps {
    projects: Project[]
    selectedId: number | null
    onSelect: (projectId: number) => void
    onCreate: () => void
}

// The project list. It doesn't keep its own state: Dashboard owns the projects
// and the selection, and the sidebar just reports clicks back up.
function Sidebar({ projects, selectedId, onSelect, onCreate }: SidebarProps) {
    return (
        <div className="side-container">
            <aside className="side-bar">
                <h2>Projects</h2>

                {projects.map((p) => (
                    <ProjectCard
                        key={p.id}
                        name={p.name}
                        description={p.description}
                        selected={p.id === selectedId}
                        onClick={() => onSelect(p.id)}
                    />
                ))}

                <button type="button" className="add-task new-project" onClick={onCreate}>
                    + New project
                </button>
            </aside>
        </div>
    )
}

export default Sidebar
