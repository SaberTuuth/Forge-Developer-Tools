import InlineAdd from '../shared/inlineadd.tsx'
import ProjectCard from './projectcard.tsx'
import './sidebar.css'
import type { Project } from '../shared/types'

interface SidebarProps {
    projects: Project[]
    selectedId: number | null
    onSelect: (projectId: number) => void
    onCreate: (name: string) => void
    onOptions: (projectId: number) => void
}

// The project list. It doesn't keep its own state: Dashboard owns the projects
// and the selection, and the sidebar just reports clicks back up.
function Sidebar({ projects, selectedId, onSelect, onCreate, onOptions }: SidebarProps) {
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
                        onOptions={() => onOptions(p.id)}
                    />
                ))}

                <InlineAdd
                    label="New project"
                    placeholder="Enter a name for this project…"
                    submitLabel="Add project"
                    maxLength={100}
                    onSubmit={onCreate}
                />
            </aside>
        </div>
    )
}

export default Sidebar
