
interface ProjectCardProps {
    name: string;
    description: string;
    selected: boolean;
    onClick: () => void;
    onOptions: () => void;
}

function ProjectCard({ name, description, selected, onClick, onOptions }: ProjectCardProps) {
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
            onClick={onOptions}
            >
                <svg viewBox="0 0 16 16" aria-hidden="true">
                    <circle cx="8" cy="3" r="1.5" />
                    <circle cx="8" cy="8" r="1.5" />
                    <circle cx="8" cy="13" r="1.5" />
                </svg>
            </button>
        </div>
    )
}
export default ProjectCard
