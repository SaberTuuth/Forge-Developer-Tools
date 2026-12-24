import { useState, type FormEvent, type ReactNode } from "react";
import { api, ApiError } from "../shared/api";
import type { User } from "../shared/types";
import "./login.css";

interface LoginPageProps {
  onLoggedIn: (user: User) => void;
}

// Line icons; they take their color from the surrounding CSS.
function Icon({ children }: { children: ReactNode }) {
  return (
    <svg
      className="login-icon"
      viewBox="0 0 24 24"
      fill="none"
      stroke="currentColor"
      strokeWidth="2"
      strokeLinecap="round"
      strokeLinejoin="round"
      aria-hidden="true"
    >
      {children}
    </svg>
  );
}

const userIcon = <Icon><circle cx="12" cy="8" r="4" /><path d="M4 21a8 8 0 0 1 16 0" /></Icon>;
const mailIcon = <Icon><rect x="3" y="5" width="18" height="14" rx="2" /><path d="m3 7 9 6 9-6" /></Icon>;
const lockIcon = <Icon><rect x="5" y="11" width="14" height="10" rx="2" /><path d="M8 11V7a4 4 0 0 1 8 0v4" /></Icon>;
const eyeIcon = <Icon><path d="M2 12s4-7 10-7 10 7 10 7-4 7-10 7S2 12 2 12Z" /><circle cx="12" cy="12" r="3" /></Icon>;
const eyeOffIcon = <Icon><path d="M2 12s4-7 10-7 10 7 10 7-4 7-10 7S2 12 2 12Z" /><circle cx="12" cy="12" r="3" /><path d="M4 4l16 16" /></Icon>;

const features = [
  { icon: <Icon><path d="M13 2 4 14h7l-1 8 9-12h-7Z" /></Icon>, lines: ["Track Build Jobs", "in Real-Time"] },
  { icon: <Icon><path d="M5 21v-7M12 21V9M19 21V3" /></Icon>, lines: ["Monitor Performance", "with Powerful Dashboards"] },
  {
    icon: <Icon><circle cx="9" cy="8" r="3.5" /><path d="M2.5 20a6.5 6.5 0 0 1 13 0M16 4.5a3.5 3.5 0 0 1 0 7M18 14.5a6.5 6.5 0 0 1 3.5 5.5" /></Icon>,
    lines: ["Collaborate with", "Your Team"],
  },
];

function LoginPage({ onLoggedIn }: LoginPageProps) {

  const [isLogin, setIsLogin] = useState(true);
  const [username, setUsername] = useState("");
  const [email, setEmail] = useState("");
  const [password, setPassword] = useState("");
  const [showPassword, setShowPassword] = useState(false);
  const [remember, setRemember] = useState(false);
  const [error, setError] = useState<string | null>(null);
  const [submitting, setSubmitting] = useState(false);

  function switchMode(login: boolean) {
    setIsLogin(login);
    setError(null);
  }

  async function handleSubmit(event: FormEvent<HTMLFormElement>) {
    event.preventDefault();
    setError(null);
    setSubmitting(true);

    try {
      const user = isLogin
        ? await api.login(username, password, remember)
        : await api.register(username, email, password);
      onLoggedIn(user);
    } catch (err) {
      setError(
        err instanceof ApiError
          ? err.message
          : "Could not reach the server. Is Server.exe running?"
      );
    } finally {
      setSubmitting(false);
    }
  }

  return (
    <main className="login-page">
      <div className="login-card">
        <section className="login-brand">
          <img src="/forge-mark.svg" alt="" className="login-logo" />
          <p className="login-wordmark">Forge</p>
          <p className="login-tagline">Build. Manage. Deploy.</p>
          <p className="login-description">
            Your all-in-one developer platform for managing builds, jobs, and projects.
          </p>
          <ul className="login-features">
            {features.map((feature) => (
              <li key={feature.lines[0]}>
                {feature.icon}
                <span>{feature.lines[0]}<br />{feature.lines[1]}</span>
              </li>
            ))}
          </ul>
        </section>

        <section className="login-panel">
          <div className="login-tabs">
            <button type="button" aria-pressed={isLogin} onClick={() => switchMode(true)}>Log In</button>
            <button type="button" aria-pressed={!isLogin} onClick={() => switchMode(false)}>Sign Up</button>
          </div>

          <h1 className="login-title">{isLogin ? "Welcome Back" : "Create Your Account"}</h1>
          <p className="login-subtitle">{isLogin ? "Sign in to continue to Forge" : "Sign up to get started with Forge"}</p>

          <form onSubmit={handleSubmit} className="login-form">
            <label htmlFor="username">Username</label>
            <div className="login-input">
              {userIcon}
              <input
                id="username"
                type="text"
                autoComplete="username"
                placeholder="Enter your username"
                value={username}
                onChange={(event) => setUsername(event.target.value)}
                required
              />
            </div>

            {!isLogin && (
              <>
                <label htmlFor="email">Email Address</label>
                <div className="login-input">
                  {mailIcon}
                  <input
                    id="email"
                    type="email"
                    autoComplete="email"
                    placeholder="you@example.com"
                    value={email}
                    onChange={(event) => setEmail(event.target.value)}
                    required
                  />
                </div>
              </>
            )}

            <label htmlFor="password">Password</label>
            <div className="login-input">
              {lockIcon}
              <input
                id="password"
                type={showPassword ? "text" : "password"}
                autoComplete={isLogin ? "current-password" : "new-password"}
                placeholder="Enter your password"
                value={password}
                onChange={(event) => setPassword(event.target.value)}
                required
              />
              <button
                type="button"
                className="login-reveal"
                aria-label={showPassword ? "Hide password" : "Show password"}
                onClick={() => setShowPassword(!showPassword)}
              >
                {showPassword ? eyeIcon : eyeOffIcon}
              </button>
            </div>

            {isLogin && (
              <label className="login-remember">
                <input type="checkbox" checked={remember} onChange={(event) => setRemember(event.target.checked)} />
                Remember Me
              </label>
            )}

            {error && <p role="alert" className="login-error">{error}</p>}

            <button type="submit" className="login-submit" disabled={submitting}>
              {submitting ? "Please wait…" : isLogin ? "Log In" : "Create Account"}
            </button>
          </form>

          <p className="login-switch">
            {isLogin ? "Don't have an account?" : "Already have an account?"}{" "}
            <button type="button" onClick={() => switchMode(!isLogin)}>
              {isLogin ? "Sign Up" : "Log In"}
            </button>
          </p>
        </section>
      </div>
    </main>
  );
}

export default LoginPage
