import type { Project, Task, User } from './types'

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

// Session token from login/register, kept in localStorage so a page reload stays logged in.
let token: string | null = readStoredToken()

function readStoredToken(): string | null {
  try {
    return localStorage.getItem(TOKEN_KEY)
  } catch {
    return null
  }
}

function setToken(value: string | null) {
  token = value
  try {
    if (value) localStorage.setItem(TOKEN_KEY, value)
    else localStorage.removeItem(TOKEN_KEY)
  } catch {
    // Storage unavailable (private mode etc.): the session just won't survive a reload.
  }
}

async function request<T>(path: string, init?: RequestInit): Promise<T> {
  const response = await fetch(`/api${path}`, {
    ...init,
    headers: {
      'Content-Type': 'application/json',
      ...(token ? { Authorization: `Bearer ${token}` } : {}),
      ...init?.headers,
    },
  })
  if (!response.ok) {
    throw new ApiError(response.status, (await response.text()) || response.statusText)
  }
  if (response.status === 204) {
    return undefined as T
  }
  return response.json() as Promise<T>
}

async function authenticate(path: string, body: object): Promise<User> {
  const result = await request<AuthResponse>(path, { method: 'POST', body: JSON.stringify(body) })
  setToken(result.token)
  return result.user
}

export const api = {
  hasToken: () => token !== null,

  register: (username: string, email: string, password: string) =>
    authenticate('/auth/register', { username, email, password }),
  login: (username: string, password: string) => authenticate('/auth/login', { username, password }),
  me: () => request<User>('/auth/me'),
  logout: async () => {
    try {
      await request<void>('/auth/logout', { method: 'POST' })
    } finally {
      setToken(null)
    }
  },

  // Planned endpoints; the server doesn't implement these yet.
  getProjects: () => request<Project[]>('/projects'),
  getProjectTasks: (projectId: number) => request<Task[]>(`/projects/${projectId}/tasks`),
  getMyTasks: () => request<Task[]>('/tasks/mine'),
}
