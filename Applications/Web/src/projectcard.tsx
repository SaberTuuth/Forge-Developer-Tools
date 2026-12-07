
interface ProjectCardProps {
    name: string;
    description: string;
    selected: boolean;
    onClick: () => void;
}

function ProjectCard({ name, description, selected, onClick }: ProjectCardProps) {
    return (
        <div className={`project-card${selected ? ' selected' : ''}`}>
            <button
                type="button"
                className="project-card-button"
                aria-pressed={selected}
                onClick={onClick}
            >
            <h3>{name}</h3>
            <p>{description}</p>
            </button>
            <button type="button"
            className="project-details-btn"
            aria-label="Project options"
            >...</button>
    
        </div>
    )
}
export default ProjectCard
