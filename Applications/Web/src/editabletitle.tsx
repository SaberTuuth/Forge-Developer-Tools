import { useState } from 'react'

interface EditableTitleProps {
    value: string
    maxLength?: number
    onSave: (title: string) => void
}

// A heading you click to rename. Enter or clicking away saves, Esc cancels.
// Empty or unchanged text is ignored, so the old title stays.
function EditableTitle({ value, maxLength, onSave }: EditableTitleProps) {
    const [editing, setEditing] = useState(false)
    const [draft, setDraft] = useState(value)

    function start() {
        setDraft(value)
        setEditing(true)
    }

    function finish(save: boolean) {
        setEditing(false)
        const text = draft.trim()
        if (save && text && text !== value) onSave(text)
    }

    if (!editing) {
        return (
            <h3 className="column-title">
                <button type="button" title="Click to rename" onClick={start}>
                    {value}
                </button>
            </h3>
        )
    }

    return (
        <input
            autoFocus
            className="column-title-input"
            aria-label="Column title"
            value={draft}
            maxLength={maxLength}
            onChange={(e) => setDraft(e.target.value)}
            onFocus={(e) => e.target.select()}
            onBlur={() => finish(true)}
            onKeyDown={(e) => {
                if (e.key === 'Enter') finish(true)
                else if (e.key === 'Escape') finish(false)
            }}
        />
    )
}

export default EditableTitle
