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

export interface Task {
  id: number
  projectId: number
  title: string
  description: string
  creatorId: number
  assigneeId: number | null
  status: TaskStatus
  priority: TaskPriority
}
