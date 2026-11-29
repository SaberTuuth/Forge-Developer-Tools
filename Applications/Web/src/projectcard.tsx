
interface ProjectCardProps {
    name: string;
    description: string;
}

function ProjectCard({ name, description }: ProjectCardProps) {
    return (
        <div className="project-card">
            <button className="project-card-button">
            <h3>{name}</h3>
            <p>{description}</p>
            </button>
        </div>
    )
}
export default ProjectCard