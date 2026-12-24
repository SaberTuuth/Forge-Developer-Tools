import { useEffect, useRef, useState } from 'react'
import InlineAdd from '../shared/inlineadd.tsx'
import TaskColumn from './taskcolumn.tsx'
import { type BoardColumn, type Project, type Task, type User } from '../shared/types'
import './taskpage.css'
import TaskOptionsDialog from './taskoptionsdialog.tsx'
import { api, ApiError, NETWORK_ERROR } from '../shared/api.ts'
import { confirmDelete, loadSettings } from '../shared/settings.ts'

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
    const [columns, setColumns] = useState<BoardColumn[]>([])
    const [tasks, setTasks] = useState<Task[]>([])
    const [loading, setLoading] = useState(false)
    const [loadedFor, setLoadedFor] = useState<number | null>(null) // project the columns/tasks above belong to
    const [error, setError] = useState<string | null>(null)
    const [members, setMembers] = useState<User[]>([]) // people tasks can be assigned to
    const [selectedTask, setSelectedTask] = useState<Task | null>(null) // task open in the options dialog
    const nextTempId = useRef(-1) // temporary ids for cards not yet saved; never clash with real (positive) ids

    const projectId = project?.id ?? null
    const ready = projectId !== null && loadedFor === projectId // don't show another project's columns while loading

    useEffect(() => {
        if (projectId === null) return
        let cancelled = false // ignore a slow response if the user has already switched project
        setLoadedFor(null)
        setColumns([])
        setTasks([])
        setError(null)
        setSelectedTask(null)
        setLoading(true)
        Promise.all([api.getColumns(projectId), api.getProjectTasks(projectId)])
            .then(([loadedColumns, loadedTasks]) => {
                if (cancelled) return
                setColumns(loadedColumns)
                setTasks(loadedTasks)
                setLoadedFor(projectId)
            })
            .catch((err) => {
                if (!cancelled) setError(describeError(err, 'Could not load the board.'))
            })
            .finally(() => {
                if (!cancelled) setLoading(false)
            })
        return () => {
            cancelled = true
        }
    }, [projectId])

    // Reload the member list when the project changes or someone is added/removed.
    const memberKey = project?.memberIds.join(',') ?? ''
    useEffect(() => {
        if (projectId === null) return
        let cancelled = false
        api.getMembers(projectId)
            .then((list) => { if (!cancelled) setMembers(list) })
            .catch(() => { if (!cancelled) setMembers([]) }) // cards just won't show assignees
        return () => {
            cancelled = true
        }
    }, [projectId, memberKey])

    if (!project || projectId === null) {
        return <div className="task-board empty">Select or create a project to see its tasks.</div>
    }

    // Local only for now: the server has no endpoint to change a task's status yet.
    async function moveTask(taskId: number, status: number) {
    const previous = tasks.find((t) => t.id === taskId)
    if (projectId === null || taskId < 0 || !previous || previous.status === status) return
    setTasks((cur) => cur.map((t) => (t.id === taskId ? { ...t, status } : t)))
    setError(null)
    try {
        await api.updateTask(projectId, taskId, { status })
    } catch (err) {
        setTasks((cur) => cur.map((t) => (t.id === taskId ? { ...t, status: previous.status } : t)))
        setError(describeError(err, 'Could not move the task. Please try again.'))
    }
}

    async function addTask(status: number, title: string) {
        if (projectId === null) return
        // Show the card straight away, then swap it for the saved one (or remove it on failure).
        const tempId = nextTempId.current--
        const priority = loadSettings().defaultPriority
        const pending: Task = {
            id: tempId,
            projectId,
            title,
            description: '',
            creatorId: 0,
            assigneeId: null,
            status,
            priority,
            dueDate: null,
        }
        setTasks((current) => [...current, pending])
        setError(null)
        try {
            const saved = await api.createTask(projectId, title, '', status, priority)
            setTasks((current) => current.map((t) => (t.id === tempId ? saved : t)))
        } catch (err) {
            setTasks((current) => current.filter((t) => t.id !== tempId))
            setError(describeError(err, 'Could not create the task. Please try again.'))
        }
    }

    async function addColumn(title: string) {
        if (projectId === null) return
        setError(null)
        try {
            const column = await api.createColumn(projectId, title)
            setColumns((current) => [...current, column])
        } catch (err) {
            setError(describeError(err, 'Could not create the column. Please try again.'))
        }
    }

    // Shows the new title straight away; puts the old one back if the server rejects it.
    async function renameColumn(key: number, title: string) {
        if (projectId === null) return
        const previous = columns.find((c) => c.key === key)?.title
        setColumns((current) => current.map((c) => (c.key === key ? { ...c, title } : c)))
        setError(null)
        try {
            await api.renameColumn(projectId, key, title)
        } catch (err) {
            if (previous !== undefined) {
                setColumns((current) => current.map((c) => (c.key === key ? { ...c, title: previous } : c)))
            }
            setError(describeError(err, 'Could not rename the column. Please try again.'))
        }
    }

    // Removes the column and the tasks in it (the server does the same). Asks first if it has tasks.
    async function deleteColumn(key: number) {
        if (projectId === null) return
        const count = tasks.filter((t) => t.status === key).length
        const title = columns.find((c) => c.key === key)?.title ?? 'this column'
        const message = count > 0
            ? `Delete "${title}" and its ${count} task${count === 1 ? '' : 's'}? This cannot be undone.`
            : `Delete the column "${title}"?`
        if (!confirmDelete(message)) return
        setError(null)
        try {
            await api.deleteColumn(projectId, key)
            setColumns((current) => current.filter((c) => c.key !== key))
            setTasks((current) => current.filter((t) => t.status !== key))
        } catch (err) {
            setError(describeError(err, 'Could not delete the column. Please try again.'))
        }
    }

    async function saveTask(task: Task) {
        setError(null)
        try {
            const updated = await api.updateTask(task.projectId, task.id, {
                title: task.title,
                description: task.description,
                status: task.status,
                priority: task.priority,
                dueDate: task.dueDate,
                assigneeId: task.assigneeId,
            })
            setTasks((current) => current.map((t) => (t.id === updated.id ? updated : t)))
        } catch (err) {
            setError(describeError(err, 'Could not save the task. Please try again.'))
        }
    }

    async function deleteTask(taskId: number) {
        if (projectId === null) return
        const title = tasks.find((t) => t.id === taskId)?.title ?? 'this task'
        if (!confirmDelete(`Delete the task "${title}"? This cannot be undone.`)) return
        setError(null)
        try {
            await api.deleteTask(projectId, taskId)
            setTasks((current) => current.filter((t) => t.id !== taskId))
            setSelectedTask(null)
        } catch (err) {
            setError(describeError(err, 'Could not delete the task. Please try again.'))
        }
    }

    // Cards still being created (negative temp id) have nothing on the server to edit yet.
    function selectTask(task: Task) {
        if (task.id > 0) setSelectedTask(task)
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
                {ready && columns.map((col) => (
                    <TaskColumn
                        key={col.key}
                        title={col.title}
                        status={col.key}
                        tasks={tasks.filter((t) => t.projectId === projectId && t.status === col.key)}
                        members={members}
                        onDropTask={moveTask}
                        onAddTask={addTask}
                        onRename={renameColumn}
                        onDelete={columns.length > 1 ? deleteColumn : undefined}
                        onSelectTask={selectTask}
                    />
                ))}
                {ready && (
                    <div className="task-column add-column">
                        <InlineAdd
                            label="Add column"
                            placeholder="Enter a title for this column…"
                            submitLabel="Add column"
                            maxLength={100}
                            onSubmit={addColumn}
                        />
                    </div>
                )}
            </div>
            <TaskOptionsDialog
                task={selectedTask}
                members={members}
                onClose={() => setSelectedTask(null)}
                onSave={saveTask}
                onDelete={deleteTask}
            />
        </div>
    )
}

export default TaskPage
