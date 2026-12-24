import { useState } from 'react'
import EditableTitle from '../shared/editabletitle.tsx'
import InlineAdd from '../shared/inlineadd.tsx'
import TaskCard from './taskcard.tsx'
import type { Task, User } from '../shared/types'

interface TaskColumnProps {
    title: string
    status: number // the column's key; tasks in this column have this status
    tasks: Task[]
    members: User[]
    onDropTask: (taskId: number, status: number) => void
    onAddTask: (status: number, title: string) => void
    onRename: (status: number, title: string) => void
    onDelete?: (status: number) => void // omitted when this is the board's only column
    onSelectTask: (task: Task) => void
}

// A board column (list). Cards can be dropped onto it to change their status, and its title
// can be clicked to rename it.
function TaskColumn({ title, status, tasks, members, onDropTask, onAddTask, onRename, onDelete, onSelectTask }: TaskColumnProps) {
    const [dragOver, setDragOver] = useState(false)

    function handleDragOver(e: React.DragEvent<HTMLElement>) {
        e.preventDefault() // required, otherwise the browser never fires onDrop
        e.dataTransfer.dropEffect = 'move'
        setDragOver(true)
    }

    function handleDragLeave(e: React.DragEvent<HTMLElement>) {
        // Ignore leaving into a child element (e.g. moving over a card inside this column).
        if (!e.currentTarget.contains(e.relatedTarget as Node | null)) setDragOver(false)
    }

    function handleDrop(e: React.DragEvent<HTMLElement>) {
        e.preventDefault()
        setDragOver(false)
        const id = Number(e.dataTransfer.getData('text/plain'))
        if (!Number.isNaN(id)) onDropTask(id, status)
    }

    return (
        <section
            className={`task-column${dragOver ? ' drag-over' : ''}`}
            onDragOver={handleDragOver}
            onDragLeave={handleDragLeave}
            onDrop={handleDrop}
        >
            <header className="task-column-header">
                <EditableTitle value={title} maxLength={100} onSave={(t) => onRename(status, t)} />
                <span className="task-count">{tasks.length}</span>
                {onDelete && (
                    <button
                        type="button"
                        className="column-delete"
                        aria-label={`Delete column ${title}`}
                        title="Delete column"
                        onClick={() => onDelete(status)}
                    >
                        ✕
                    </button>
                )}
            </header>

            <div className="task-list">
                {tasks.map((task) => (
                    <TaskCard key={task.id} task={task} assignee={members.find((m) => m.id === task.assigneeId)} onSelect={onSelectTask} />
                ))}
            </div>

            <InlineAdd
                label="Add task"
                placeholder="Enter a title for this task…"
                submitLabel="Add task"
                maxLength={200} // same limit the server enforces
                keepOpen
                onSubmit={(text) => onAddTask(status, text)}
            />
        </section>
    )
}

export default TaskColumn
