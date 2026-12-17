import {useEffect, useState, useRef} from 'react';
import type {Task} from './types';

interface TaskOptionsDialogProps {
  task: Task | null;   // null = closed
  onClose: () => void;
  onSave: (task: Task) => void;
  onDelete: (taskId: number) => void;
}

function TaskOptionsDialog({task, onClose, onSave, onDelete}: TaskOptionsDialogProps) {
    const dialogRef = useRef<HTMLDialogElement>(null);
  const [name, setName] = useState('');
  const [description, setDescription] = useState('');

    // Open/close the dialog and load the task's values into the form.
    useEffect(() => {
        const dialog = dialogRef.current;
        if (!dialog) return;
        if (task) {
            setName(task.title);
            setDescription(task.description);
            if (!dialog.open) dialog.showModal();
        } else if (dialog.open) {
            dialog.close();
        }
}, [task]);

    function handleSubmit(e: React.FormEvent) {
        e.preventDefault();
        if (!task || !name.trim()) return;
        onSave({...task, title: name.trim(), description: description.trim()});
        onClose();
    }

    return (
        <dialog
            ref={dialogRef}
            className="project-dialog"
            onClose={onClose}   // fires on Esc too, keeping parent state in sync
            onClick={(e) => { if (e.target === dialogRef.current) onClose(); }}   // backdrop click
        >
            <form onSubmit={handleSubmit}>
                <h2>Task options</h2>
                <label>
                    Title:
                    <input
                        type="text"
                        value={name}
                        onChange={(e) => setName(e.target.value)}
                        required
                    />
                </label>
                <label>
                    Description:
                    <textarea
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