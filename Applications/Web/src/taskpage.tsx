import { useEffect, useRef, useState } from 'react'
import TaskColumn from './taskcolumn.tsx'
import { TaskPriority, TaskStatus, type Project, type Task } from './types'
import './taskpage.css'
import { api, ApiError, NETWORK_ERROR } from './api.ts'

const COLUMNS: { status: TaskStatus; title: string }[] = [
    { status: TaskStatus.Todo, title: 'To Do' },
    { status: TaskStatus.InProgress, title: 'In Progress' },
    { status: TaskStatus.InReview, title: 'In Review' },
    { status: TaskStatus.Done, title: 'Done' },
]

// Turns any thrown value into a message the user can act on.
function describeError(err: unknown, fallback: string): string {
    if (!(err instanceof ApiError)) return fallback
    switch (err.status) {
        case NETWORK_ERROR:
        case 502: // the dev proxy answers 502/504 when the C++ server isn't running
        case 503:
        case 504:
            return 'Cannot reach the server. Check that it is running and try again.'
        case 401:
            return 'Your session has expired. Please log in again.'
        case 403:
            return 'You are not a member of this project.'
        case 404:
            return 'This project no longer exists.'
        case 400:
            return err.message // the server's validation message, e.g. "Task title is required."
        default:
            return fallback
    }
}

interface TaskPageProps {
    project: Project | null
}

// Trello-style board for the selected project: one column per task status, cards drag between columns.
function TaskPage({ project }: TaskPageProps) {
    const [tasks, setTasks] = useState<Task[]>([])
    const [loading, setLoading] = useState(false)
    const [error, setError] = useState<string | null>(null)
    const nextTempId = useRef(-1) // temporary ids for cards not yet saved; never clash with real (positive) ids

    const projectId = project?.id ?? null

    useEffect(() => {
        if (projectId === null) return
        let cancelled = false // ignore a slow response if the user has already switched project
        setTasks([])
        setError(null)
        setLoading(true)
        api.getProjectTasks(projectId)
            .then((loaded) => {
                if (!cancelled) setTasks(loaded)
            })
            .catch((err) => {
                if (!cancelled) setError(describeError(err, 'Could not load tasks.'))
            })
            .finally(() => {
                if (!cancelled) setLoading(false)
            })
        return () => {
            cancelled = true
        }
    }, [projectId])

    if (!project || projectId === null) {
        return <div className="task-board empty">Select or create a project to see its tasks.</div>
    }

    // Local only for now: the server has no endpoint to change a task's status yet.
    function moveTask(taskId: number, status: TaskStatus) {
        setTasks((current) => current.map((t) => (t.id === taskId ? { ...t, status } : t)))
    }

    async function addTask(status: TaskStatus, title: string) {
        if (projectId === null) return
        // Show the card straight away, then swap it for the saved one (or remove it on failure).
        const tempId = nextTempId.current--
        const pending: Task = {
            id: tempId,
            projectId,
            title,
            description: '',
            creatorId: 0,
            assigneeId: null,
            status,
            priority: TaskPriority.Medium,
        }
        setTasks((current) => [...current, pending])
        setError(null)
        try {
            const saved = await api.createTask(projectId, title, '', status)
            setTasks((current) => current.map((t) => (t.id === tempId ? saved : t)))
        } catch (err) {
            setTasks((current) => current.filter((t) => t.id !== tempId))
            setError(describeError(err, 'Could not create the task. Please try again.'))
        }
    }

    return (
        <div className="task-page">
            {error && (
                <div className="task-error" role="alert">
                    <span>{error}</span>
                    <button type="button" aria-label="Dismiss" onClick={() => setError(null)}>
                        ✕
                    </button>
                </div>
            )}
            {loading && <div className="task-loading">Loading tasks…</div>}
            <div className="task-board">
                {COLUMNS.map((col) => (
                    <TaskColumn
                        key={col.status}
                        title={col.title}
                        status={col.status}
                        tasks={tasks.filter((t) => t.projectId === projectId && t.status === col.status)}
                        onDropTask={moveTask}
                        onAddTask={addTask}
                    />
                ))}
            </div>
        </div>
    )
}

export default TaskPage
