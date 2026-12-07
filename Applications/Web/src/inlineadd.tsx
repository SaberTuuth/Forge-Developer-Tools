import { useState } from 'react'

interface InlineAddProps {
    label: string // "task" -> a "+ Add task" button
    placeholder: string
    submitLabel: string
    maxLength?: number
    keepOpen?: boolean // stay open after adding, so several items can be added in a row
    onSubmit: (text: string) => void | Promise<void>
}

// The one "add something" control used for tasks, columns and projects: a "+ Add ..." button that
// turns into a small text box with Add / cancel. Enter adds, Shift+Enter is a new line, Esc cancels.
function InlineAdd({ label, placeholder, submitLabel, maxLength, keepOpen = false, onSubmit }: InlineAddProps) {
    const [adding, setAdding] = useState(false)
    const [draft, setDraft] = useState('')

    function close() {
        setAdding(false)
        setDraft('')
    }

    function submit(e: React.SyntheticEvent) {
        e.preventDefault() // stop the form from reloading the page
        const text = draft.trim()
        if (!text) return
        void onSubmit(text)
        if (keepOpen) setDraft('')
        else close()
    }

    function handleKeyDown(e: React.KeyboardEvent<HTMLTextAreaElement>) {
        if (e.key === 'Enter' && !e.shiftKey) submit(e)
    }

    if (!adding) {
        return (
            <div className="inline-add">
                <button type="button" className="add-task" onClick={() => setAdding(true)}>
                    + {label}
                </button>
            </div>
        )
    }

    return (
        <div className="inline-add">
            <form
                className="add-task-form"
                onSubmit={submit}
                onKeyDown={(e) => e.key === 'Escape' && close()} // works from the text box or the buttons
            >
                <textarea
                    autoFocus
                    rows={2}
                    placeholder={placeholder}
                    maxLength={maxLength}
                    value={draft}
                    onChange={(e) => setDraft(e.target.value)}
                    onKeyDown={handleKeyDown}
                />
                <div className="add-task-actions">
                    <button type="submit" className="add-task-submit">{submitLabel}</button>
                    <button type="button" className="add-task-cancel" aria-label="Cancel" onClick={close}>
                        ✕
                    </button>
                </div>
            </form>
        </div>
    )
}

export default InlineAdd
