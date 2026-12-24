// Mirrors the C++ entities. Keep these in sync with:
//   Libraries/Core/include/user.h
//   Libraries/Project/include/project.h
//   Libraries/Tasks/include/task.h

// Same order as the C++ enums: the server stores and sends them as integers.
export const TaskStatus = {
  Todo: 0,
  InProgress: 1,
  InReview: 2,
  Done: 3,
} as const
export type TaskStatus = (typeof TaskStatus)[keyof typeof TaskStatus]

export const TaskPriority = {
  Low: 0,
  Medium: 1,
  High: 2,
  Critical: 3,
} as const
export type TaskPriority = (typeof TaskPriority)[keyof typeof TaskPriority]

export interface User {
  id: number
  email?: string // only sent for the logged-in user, not in member lists
  username: string
  displayName: string
}

export interface Project {
  id: number
  name: string
  description: string
  ownerId: number
  memberIds: number[]
}

// A column on a project's board. A task is in the column whose key equals its status.
// The default columns (keys 0-3) match TaskStatus; users can add more, so keys can be higher.
export interface BoardColumn {
  key: number
  title: string
}

export interface Task {
  id: number
  projectId: number
  title: string
  description: string
  creatorId: number
  assigneeId: number | null
  status: number // key of the board column the task is in
  priority: TaskPriority
  dueDate: string | null // "YYYY-MM-DD"
}

export interface ChecklistItem {
  id: number
  taskId: number
  text: string
  done: boolean
}

export interface Attachment {
  id: number
  taskId: number
  filename: string
  mimeType: string
  size: number // bytes
}
