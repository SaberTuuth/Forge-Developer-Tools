import {useState} from 'react'
import ProjectCard from './projectcard.tsx'

interface DraftProject {
    id: number
    name: string
    description: string
}

function Sidebar () {

    const [projects, setProjects] = useState<DraftProject[]>([])

   function addProject() {
        setProjects((current) => [
            ...current,
            {
                id: Date.now(),                       // simple unique key until the server assigns ids
                name: `Project ${current.length + 1}`,
                description: 'New project',
            },
        ])
    }

    return (
        <div className="side-container">
            <aside className="side-bar">
                <h2>Projects</h2>

                {projects.map((p) => (
                    <ProjectCard key={p.id} name={p.name} description={p.description} />
                ))}
                
                <button type="button" onClick={addProject}>New Project</button>

            </aside>
        </div>
    )
}

export default Sidebar