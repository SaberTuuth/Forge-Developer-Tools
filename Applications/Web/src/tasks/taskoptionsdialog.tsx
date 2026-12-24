import { useEffect, useRef, useState } from 'react';
import { api, ApiError } from '../shared/api';
import { TaskPriority, type Attachment, type ChecklistItem, type Task, type User } from '../shared/types';
import './taskdialog.css';
import { confirmDelete } from '../shared/settings';

interface TaskOptionsDialogProps {
    task: Task | null;   // null = closed
    members: User[];     // who the task can be assigned to
    onClose: () => void;
    onSave: (task: Task) => void;
    onDelete: (taskId: number) => void;
}

const PRIORITIES = [
    { value: TaskPriority.Low, label: 'Low' },
    { value: TaskPriority.Medium, label: 'Medium' },
    { value: TaskPriority.High, label: 'High' },
    { value: TaskPriority.Critical, label: 'Critical' },
];

// Browsers can show these safely inline; anything else (svg, html...) is only offered as a download.
const PREVIEWABLE = ['image/png', 'image/jpeg', 'image/gif', 'image/webp'];

function formatSize(bytes: number): string {
    if (bytes < 1024) return `${bytes} B`;
    if (bytes < 1024 * 1024) return `${(bytes / 1024).toFixed(1)} KB`;
    return `${(bytes / (1024 * 1024)).toFixed(1)} MB`;
}

function errorText(err: unknown, fallback: string): string {
    return err instanceof ApiError && err.message ? err.message : fallback;
}

// One attached file: a thumbnail for images, name and size, download and remove buttons.
function AttachmentRow({ attachment, projectId, onRemove, onError }: {
    attachment: Attachment;
    projectId: number;
    onRemove: (attachment: Attachment) => void;
    onError: (message: string) => void;
}) {
    const [previewUrl, setPreviewUrl] = useState<string | null>(null);

    useEffect(() => {
        if (!PREVIEWABLE.includes(attachment.mimeType)) return;
        let cancelled = false;
        let url: string | null = null;
        api.downloadAttachment(projectId, attachment.taskId, attachment.id)
            .then((blob) => {
                if (cancelled) return;
                url = URL.createObjectURL(blob);
                setPreviewUrl(url);
            })
            .catch(() => { /* no thumbnail; the file can still be downloaded */ });
        return () => {
            cancelled = true;
            if (url) URL.revokeObjectURL(url);
        };
    }, [attachment, projectId]);

    async function download() {
        try {
            const blob = await api.downloadAttachment(projectId, attachment.taskId, attachment.id);
            const url = URL.createObjectURL(blob);
            const link = document.createElement('a');
            link.href = url;
            link.download = attachment.filename; // download, never navigate: keeps uploaded html/svg from running
            link.click();
            setTimeout(() => URL.revokeObjectURL(url), 1000);
        } catch (err) {
            onError(errorText(err, 'Could not download the file.'));
        }
    }

    return (
        <li className="td-attachment">
            {previewUrl
                ? <img src={previewUrl} alt="" className="td-thumb" />
                : <span className="td-thumb td-thumb-file">📄</span>}
            <span className="td-attachment-info">
                <span className="td-attachment-name">{attachment.filename}</span>
                <span className="td-muted">{formatSize(attachment.size)}</span>
            </span>
            <button type="button" onClick={download}>Download</button>
            <button type="button" aria-label={`Remove ${attachment.filename}`} onClick={() => onRemove(attachment)}>✕</button>
        </li>
    );
}

function TaskOptionsDialog({ task, members, onClose, onSave, onDelete }: TaskOptionsDialogProps) {
    const dialogRef = useRef<HTMLDialogElement>(null);
    const fileInputRef = useRef<HTMLInputElement>(null);
    const [name, setName] = useState('');
    const [description, setDescription] = useState('');
    const [priority, setPriority] = useState<TaskPriority>(TaskPriority.Medium);
    const [dueDate, setDueDate] = useState('');          // "" = no due date
    const [assigneeId, setAssigneeId] = useState<number | null>(null);
    const [checklist, setChecklist] = useState<ChecklistItem[]>([]);
    const [attachments, setAttachments] = useState<Attachment[]>([]);
    const [newItem, setNewItem] = useState('');
    const [showLabel, setShowLabel] = useState(false);   // which tool panels are open
    const [showList, setShowList] = useState(false);
    const [showDate, setShowDate] = useState(false);
    const [uploading, setUploading] = useState(false);
    const [error, setError] = useState<string | null>(null);

    // Open/close the dialog and load the task's values into the form.
    useEffect(() => {
        const dialog = dialogRef.current;
        if (!dialog) return;
        if (task) {
            setName(task.title);
            setDescription(task.description);
            setPriority(task.priority);
            setDueDate(task.dueDate ?? '');
            setAssigneeId(task.assigneeId);
            setChecklist([]);
            setAttachments([]);
            setNewItem('');
            setShowLabel(false);
            setShowList(false);
            setShowDate(false);
            setError(null);
            if (!dialog.open) dialog.showModal();
        } else if (dialog.open) {
            dialog.close();
        }
    }, [task]);

    // Checklist and attachments belong to the task and live on the server; load them when a task opens.
    useEffect(() => {
        if (!task) return;
        let cancelled = false;
        api.getChecklist(task.projectId, task.id)
            .then((items) => { if (!cancelled) setChecklist(items); })
            .catch((err) => { if (!cancelled) setError(errorText(err, 'Could not load the checklist.')); });
        api.getAttachments(task.projectId, task.id)
            .then((list) => { if (!cancelled) setAttachments(list); })
            .catch((err) => { if (!cancelled) setError(errorText(err, 'Could not load the attachments.')); });
        return () => { cancelled = true; };
    }, [task]);

    function handleSubmit(e: React.FormEvent) {
        e.preventDefault();
        if (!task || !name.trim()) return;
        onSave({ ...task, title: name.trim(), description: description.trim(), priority, dueDate: dueDate || null, assigneeId });
        onClose();
    }

    // ----- checklist (saved immediately, like ticking a box should be) -----

    async function addItem() {
        const text = newItem.trim();
        if (!task || !text) return;
        setError(null);
        try {
            const item = await api.addChecklistItem(task.projectId, task.id, text);
            setChecklist((current) => [...current, item]);
            setNewItem('');
        } catch (err) {
            setError(errorText(err, 'Could not add the item.'));
        }
    }

    async function toggleItem(item: ChecklistItem) {
        if (!task) return;
        setError(null);
        setChecklist((current) => current.map((i) => (i.id === item.id ? { ...i, done: !i.done } : i)));
        try {
            await api.updateChecklistItem(task.projectId, task.id, item.id, { done: !item.done });
        } catch (err) {
            setChecklist((current) => current.map((i) => (i.id === item.id ? item : i)));
            setError(errorText(err, 'Could not update the item.'));
        }
    }

    async function removeItem(item: ChecklistItem) {
        if (!task) return;
        if (!confirmDelete(`Delete the checklist item "${item.text}"?`)) return;
        setError(null);
        try {
            await api.deleteChecklistItem(task.projectId, task.id, item.id);
            setChecklist((current) => current.filter((i) => i.id !== item.id));
        } catch (err) {
            setError(errorText(err, 'Could not remove the item.'));
        }
    }

    // ----- attachments -----

    async function handleFiles(e: React.ChangeEvent<HTMLInputElement>) {
        const files = Array.from(e.target.files ?? []);
        e.target.value = ''; // so picking the same file again still fires onChange
        if (!task || files.length === 0) return;
        setError(null);
        setUploading(true);
        for (const file of files) {
            try {
                const saved = await api.uploadAttachment(task.projectId, task.id, file);
                setAttachments((current) => [...current, saved]);
            } catch (err) {
                setError(`${file.name}: ${errorText(err, 'Could not upload the file.')}`);
            }
        }
        setUploading(false);
    }

    async function removeAttachment(attachment: Attachment) {
        if (!task) return;
        if (!confirmDelete("Delete this attachment? This cannot be undone.")) return;
        setError(null);
        try {
            await api.deleteAttachment(task.projectId, task.id, attachment.id);
            setAttachments((current) => current.filter((a) => a.id !== attachment.id));
        } catch (err) {
            setError(errorText(err, 'Could not remove the file.'));
        }
    }

    const doneCount = checklist.filter((i) => i.done).length;
    const priorityLabel = PRIORITIES.find((p) => p.value === priority)?.label;

    return (
        <dialog
            ref={dialogRef}
            className="project-dialog task-dialog"
            onClose={onClose}   // fires on Esc too, keeping parent state in sync
            onClick={(e) => { if (e.target === dialogRef.current) onClose(); }}   // backdrop click
        >
            <form onSubmit={handleSubmit}>
                <input
                    className="td-title"
                    type="text"
                    aria-label="Task title"
                    placeholder="Task title"
                    value={name}
                    maxLength={200}
                    onChange={(e) => setName(e.target.value)}
                    required
                />

                <div className="td-toolbar">
                    <button type="button" className={showLabel ? 'active' : ''} onClick={() => setShowLabel((v) => !v)}>
                        Label: {priorityLabel}
                    </button>
                    <button type="button" className={showList || checklist.length > 0 ? 'active' : ''} onClick={() => setShowList((v) => !v)}>
                        Checklist
                    </button>
                    <button type="button" className={showDate || dueDate ? 'active' : ''} onClick={() => setShowDate((v) => !v)}>
                        Dates
                    </button>
                    <button type="button" disabled={uploading} onClick={() => fileInputRef.current?.click()}>
                        {uploading ? 'Uploading…' : 'Attachments'}
                    </button>
                    <input ref={fileInputRef} type="file" multiple hidden onChange={handleFiles} />
                </div>

                {error && <p className="td-error" role="alert">{error}</p>}

                {showLabel && (
                    <div className="td-panel td-priorities" role="radiogroup" aria-label="Priority">
                        {PRIORITIES.map((p) => (
                            <button
                                key={p.value}
                                type="button"
                                role="radio"
                                aria-checked={priority === p.value}
                                className={`td-priority priority-${p.value}${priority === p.value ? ' selected' : ''}`}
                                onClick={() => setPriority(p.value)}
                            >
                                {p.label}
                            </button>
                        ))}
                    </div>
                )}

                {(showDate || dueDate) && (
                    <div className="td-panel">
                        <label>
                            Due by
                            <span className="td-date-row">
                                <input type="date" value={dueDate} onChange={(e) => setDueDate(e.target.value)} />
                                {dueDate && <button type="button" onClick={() => setDueDate('')}>Clear</button>}
                            </span>
                        </label>
                    </div>
                )}

                {(showList || checklist.length > 0) && (
                    <div className="td-panel">
                        <h3>Checklist {checklist.length > 0 && <span className="td-muted">{doneCount}/{checklist.length}</span>}</h3>
                        {checklist.length > 0 && (
                            <progress className="td-progress" max={checklist.length} value={doneCount} />
                        )}
                        <ul className="td-list">
                            {checklist.map((item) => (
                                <li key={item.id}>
                                    <label className={item.done ? 'td-done' : ''}>
                                        <input type="checkbox" checked={item.done} onChange={() => toggleItem(item)} />
                                        <span>{item.text}</span>
                                    </label>
                                    <button type="button" aria-label={`Remove ${item.text}`} onClick={() => removeItem(item)}>✕</button>
                                </li>
                            ))}
                        </ul>
                        <div className="td-add-row">
                            <input
                                type="text"
                                placeholder="Add an item"
                                value={newItem}
                                maxLength={200}
                                onChange={(e) => setNewItem(e.target.value)}
                                onKeyDown={(e) => { if (e.key === 'Enter') { e.preventDefault(); addItem(); } }}
                            />
                            <button type="button" disabled={!newItem.trim()} onClick={addItem}>Add</button>
                        </div>
                    </div>
                )}

                {attachments.length > 0 && task && (
                    <div className="td-panel">
                        <h3>Attachments <span className="td-muted">{attachments.length}</span></h3>
                        <ul className="td-list">
                            {attachments.map((a) => (
                                <AttachmentRow key={a.id} attachment={a} projectId={task.projectId} onRemove={removeAttachment} onError={setError} />
                            ))}
                        </ul>
                    </div>
                )}

                <label className="td-assignee">
                    Assigned to
                    <select
                        value={assigneeId ?? ''}
                        onChange={(e) => setAssigneeId(e.target.value === '' ? null : Number(e.target.value))}
                    >
                        <option value="">Unassigned</option>
                        {members.map((m) => (
                            <option key={m.id} value={m.id}>{m.displayName}</option>
                        ))}
                    </select>
                </label>

                <label className="td-description">
                    Description
                    <textarea
                        rows={6}
                        value={description}
                        onChange={(e) => setDescription(e.target.value)}
                    />
                </label>

                <div className="project-dialog-actions">
                    <button type="button" onClick={onClose}>Cancel</button>
                    <button type="submit" className="primary">Save</button>
                    <button type="button" onClick={() => { if (task) onDelete(task.id); }}>Delete</button>
                </div>
            </form>
        </dialog>
    );
}

export default TaskOptionsDialog;
