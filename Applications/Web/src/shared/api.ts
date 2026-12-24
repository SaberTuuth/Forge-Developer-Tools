import { TaskPriority, TaskStatus, type Attachment, type BoardColumn, type ChecklistItem, type Project, type Task, type User } from './types'

// Thin wrapper over fetch for the C++ Server's HTTP API (Applications/Server/HttpApi.cpp).
// In dev, Vite proxies /api to the server (see vite.config.ts), so there's no CORS to deal with.

export class ApiError extends Error {
  readonly status: number
  constructor(status: number, message: string) {
    super(message)
    this.status = status
  }
}

export interface AuthResponse {
  token: string
  user: User
}

const TOKEN_KEY = 'forge.token'

// Session token from login/register. "Remember Me" keeps it in localStorage (survives closing the
// browser); otherwise it goes in sessionStorage (survives a page reload only).
let token: string | null = readStoredToken()

function readStoredToken(): string | null {
  try {
    return localStorage.getItem(TOKEN_KEY) ?? sessionStorage.getItem(TOKEN_KEY)
  } catch {
    return null
  }
}

function setToken(value: string | null, remember = true) {
  token = value
  try {
    localStorage.removeItem(TOKEN_KEY)
    sessionStorage.removeItem(TOKEN_KEY)
    if (value) (remember ? localStorage : sessionStorage).setItem(TOKEN_KEY, value)
  } catch {
    // Storage unavailable (private mode etc.): the session just won't survive a reload.
  }
}

// status 0 means the request never got a response (server down, network error).
export const NETWORK_ERROR = 0

async function request<T>(path: string, init?: RequestInit): Promise<T> {
  let response: Response
  try {
    response = await fetch(`/api${path}`, {
      ...init,
      headers: {
        'Content-Type': 'application/json',
        ...(token ? { Authorization: `Bearer ${token}` } : {}),
        ...init?.headers,
      },
    })
  } catch {
    throw new ApiError(NETWORK_ERROR, 'Cannot reach the server. Is it running?')
  }
  if (!response.ok) {
    let message = ''
    try {
      message = await response.text()
    } catch {
      // body unreadable: fall back to the status text
    }
    throw new ApiError(response.status, message || response.statusText || `Request failed (${response.status}).`)
  }
  if (response.status === 204) {
    return undefined as T
  }
  try {
    return (await response.json()) as T
  } catch {
    // e.g. the server answered 200 with an empty body
    throw new ApiError(response.status, 'Server sent an invalid response.')
  }
}

async function authenticate(path: string, body: object, remember = true): Promise<User> {
  const result = await request<AuthResponse>(path, { method: 'POST', body: JSON.stringify(body) })
  setToken(result.token, remember)
  return result.user
}

export const api = {
  hasToken: () => token !== null,

  register: (username: string, email: string, password: string) =>
    authenticate('/auth/register', { username, email, password }),
  login: (username: string, password: string, remember: boolean) =>
    authenticate('/auth/login', { username, password }, remember),
  me: () => request<User>('/auth/me'),
  logout: async () => {
    try {
      await request<void>('/auth/logout', { method: 'POST' })
    } finally {
      setToken(null)
    }
  },

  // Projects
  getProjects: () => request<Project[]>('/projects'),
  createProject: (name: string, description: string) =>
    request<Project>('/projects', { method: 'POST', body: JSON.stringify({ name, description }) }),
  updateProject: (projectId: number, name: string, description: string) =>
    request<Project>(`/projects/${projectId}`, { method: 'PUT', body: JSON.stringify({ name, description }) }),
  deleteProject: (projectId: number) => request<void>(`/projects/${projectId}`, { method: 'DELETE' }),

  getMembers: (projectId: number) => request<User[]>(`/projects/${projectId}/members`),
  addMember: (projectId: number, username: string) =>
    request<User>(`/projects/${projectId}/members`, { method: 'POST', body: JSON.stringify({ username }) }),
  removeMember: (projectId: number, userId: number) =>
    request<void>(`/projects/${projectId}/members/${userId}`, { method: 'DELETE' }),

  // Columns
  getColumns: (projectId: number) => request<BoardColumn[]>(`/projects/${projectId}/columns`),
  createColumn: (projectId: number, title: string) =>
    request<BoardColumn>(`/projects/${projectId}/columns`, { method: 'POST', body: JSON.stringify({ title }) }),
  renameColumn: (projectId: number, key: number, title: string) =>
    request<BoardColumn>(`/projects/${projectId}/columns/${key}`, { method: 'PATCH', body: JSON.stringify({ title }) }),

  deleteColumn: (projectId: number, key: number) =>
    request<void>(`/projects/${projectId}/columns/${key}`, { method: 'DELETE' }),

  // Tasks
  getProjectTasks:(projectId: number) => request<Task[]>(`/projects/${projectId}/tasks`),
  createTask: (
    projectId: number,
    title: string,
    description = '',
    status: number = TaskStatus.Todo,
    priority: TaskPriority = TaskPriority.Medium,
  ) =>
    request<Task>(`/projects/${projectId}/tasks`, {
      method: 'POST',
      body: JSON.stringify({ title, description, status, priority }),
    }),


  getChecklist: (projectId: number, taskId: number) =>
    request<ChecklistItem[]>(`/projects/${projectId}/tasks/${taskId}/checklist`),
  addChecklistItem: (projectId: number, taskId: number, text: string) =>
    request<ChecklistItem>(`/projects/${projectId}/tasks/${taskId}/checklist`, { method: 'POST', body: JSON.stringify({ text }) }),
  updateChecklistItem: (projectId: number, taskId: number, itemId: number, updates: { text?: string; done?: boolean }) =>
    request<ChecklistItem>(`/projects/${projectId}/tasks/${taskId}/checklist/${itemId}`, { method: 'PATCH', body: JSON.stringify(updates) }),
  deleteChecklistItem: (projectId: number, taskId: number, itemId: number) =>
    request<void>(`/projects/${projectId}/tasks/${taskId}/checklist/${itemId}`, { method: 'DELETE' }),

  getAttachments: (projectId: number, taskId: number) =>
    request<Attachment[]>(`/projects/${projectId}/tasks/${taskId}/attachments`),
  // The file itself is the request body; its name goes in the query string.
  uploadAttachment: (projectId: number, taskId: number, file: File) =>
    request<Attachment>(`/projects/${projectId}/tasks/${taskId}/attachments?name=${encodeURIComponent(file.name)}`, {
      method: 'POST',
      headers: { 'Content-Type': file.type || 'application/octet-stream' },
      body: file,
    }),
  // Plain <a>/<img> can't send the login token, so the file is fetched here and shown via a blob URL.
  downloadAttachment: async (projectId: number, taskId: number, attachmentId: number): Promise<Blob> => {
    let response: Response
    try {
      response = await fetch(`/api/projects/${projectId}/tasks/${taskId}/attachments/${attachmentId}`, {
        headers: token ? { Authorization: `Bearer ${token}` } : {},
      })
    } catch {
      throw new ApiError(NETWORK_ERROR, 'Cannot reach the server. Is it running?')
    }
    if (!response.ok) throw new ApiError(response.status, (await response.text()) || response.statusText)
    return response.blob()
  },
  deleteAttachment: (projectId: number, taskId: number, attachmentId: number) =>
    request<void>(`/projects/${projectId}/tasks/${taskId}/attachments/${attachmentId}`, { method: 'DELETE' }),

  // Planned endpoint; the server doesn't implement this yet.
  getMyTasks: () => request<Task[]>('/tasks/mine'),
  deleteTask: (projectId: number, taskId: number) => request<void>(`/projects/${projectId}/tasks/${taskId}`, { method: 'DELETE' }),
  updateTask: (projectId: number, taskId: number, updates: Partial<Omit<Task, 'id' | 'projectId'>>) =>
    request<Task>(`/projects/${projectId}/tasks/${taskId}`, { method: 'PATCH', body: JSON.stringify(updates) }),

  // Users
  updateDisplayName: (displayName: string) =>
    request<User>('/auth/me', { method: 'PATCH', body: JSON.stringify({ displayName }) }),
}
