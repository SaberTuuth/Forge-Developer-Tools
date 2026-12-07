import { useState } from 'react'
import TaskCard from './taskcard.tsx'
import type { Task, TaskStatus } from './types'

interface TaskColumnProps {
    title: string
    status: TaskStatus
    tasks: Task[]
    onDropTask: (taskId: number, status: TaskStatus) => void
    onAddTask: (status: TaskStatus, title: string) => void
}

// A board column (list). Cards can be dropped onto it to change their status.
function TaskColumn({ title, status, tasks, onDropTask, onAddTask }: TaskColumnProps) {
    const [dragOver, setDragOver] = useState(false)
    const [adding, setAdding] = useState(false) // is the "new task" text box open?
    const [draft, setDraft] = useState('')

    function closeForm() {
        setAdding(false)
        setDraft('')
    }

    function submitTask(e: React.SyntheticEvent) {
        e.preventDefault() // stop the form from reloading the page
        const text = draft.trim()
        if (!text) return
        onAddTask(status, text)
        setDraft('') // keep the box open so several tasks can be added in a row
    }

    function handleKeyDown(e: React.KeyboardEvent<HTMLTextAreaElement>) {
        if (e.key === 'Enter' && !e.shiftKey) submitTask(e) // Enter adds, Shift+Enter is a new line
    }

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
                <h3>{title}</h3>
                <span className="task-count">{tasks.length}</span>
            </header>

            <div className="task-list">
                {tasks.map((task) => (
                    <TaskCard key={task.id} task={task} />
                ))}
            </div>

            {adding ? (
                <form
                    className="add-task-form"
                    onSubmit={submitTask}
                    onKeyDown={(e) => e.key === 'Escape' && closeForm()} // works from the text box or the buttons
                >
                    <textarea
                        autoFocus
                        rows={2}
                        maxLength={200} // same limit the server enforces
                        placeholder="Enter a title for this task…"
                        value={draft}
                        onChange={(e) => setDraft(e.target.value)}
                        onKeyDown={handleKeyDown}
                    />
                    <div className="add-task-actions">
                        <button type="submit" className="add-task-submit">Add task</button>
                        <button type="button" className="add-task-cancel" aria-label="Cancel" onClick={closeForm}>
                            ✕
                        </button>
                    </div>
                </form>
            ) : (
                <button type="button" className="add-task" onClick={() => setAdding(true)}>
                    + Add task
                </button>
            )}
        </section>
    )
}

export default TaskColumn
