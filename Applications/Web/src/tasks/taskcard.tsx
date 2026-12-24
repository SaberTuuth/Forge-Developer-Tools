import type { Task, User } from '../shared/types'

const PRIORITY_LABELS = ['Low', 'Medium', 'High', 'Critical']

interface TaskCardProps {
    task: Task
    assignee?: User
    onSelect: (task: Task) => void
}

// One task on the board. Dragging it stores the task id so the column it's dropped on can move it.
function TaskCard({ task, assignee, onSelect }: TaskCardProps) {
    function handleDragStart(e: React.DragEvent<HTMLDivElement>) {
        e.dataTransfer.setData('text/plain', String(task.id))
        e.dataTransfer.effectAllowed = 'move'
    }

    return (
        <div className="task-card" draggable onDragStart={handleDragStart} onClick={() => onSelect(task)}>
            <span className={`task-priority priority-${task.priority}`}>
                {PRIORITY_LABELS[task.priority]}
            </span>
            <h4>{task.title}</h4>
            {task.description && <p>{task.description}</p>}
            {task.dueDate && <span className="task-due">Due {task.dueDate}</span>}
            {assignee && (
                <span className="task-assignee" title={`Assigned to ${assignee.displayName}`}>
                    {assignee.displayName[0]?.toUpperCase() ?? '?'}
                </span>
            )}
        </div>
    )
}

export default TaskCard
