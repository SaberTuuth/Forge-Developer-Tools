import { useState, type FormEvent } from "react";
import { api, ApiError } from "./api";
import type { User } from "./types";

interface LoginPageProps {
  onLoggedIn: (user: User) => void;
}

function LoginPage({ onLoggedIn }: LoginPageProps) {

  const [isLogin, setIsLogin] = useState(true);
  const [username, setUsername] = useState("");
  const [email, setEmail] = useState("");
  const [password, setPassword] = useState("");
  const [error, setError] = useState<string | null>(null);
  const [submitting, setSubmitting] = useState(false);

  async function handleSubmit(event: FormEvent<HTMLFormElement>) {
    event.preventDefault();
    setError(null);
    setSubmitting(true);

    try {
      const user = isLogin
        ? await api.login(username, password)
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
    <div>
      <h1>{isLogin ? "Log In" : "Sign Up"}</h1>

      <form onSubmit={handleSubmit}>
        <div>
          <label htmlFor="username">Username:</label>
          <input
            id="username"
            type="text"
            autoComplete="username"
            value={username}
            onChange={(event) => setUsername(event.target.value)}
            required
          />
        </div>

        <br />

        {!isLogin && (
          <>
            <div>
              <label htmlFor="email">Email:</label>
              <input
                id="email"
                type="email"
                autoComplete="email"
                value={email}
                onChange={(event) => setEmail(event.target.value)}
                required
              />
            </div>

            <br />
          </>
        )}

        <div>
          <label htmlFor="password">Password:</label>
          <input
            id="password"
            type="password"
            autoComplete={isLogin ? "current-password" : "new-password"}
            value={password}
            onChange={(event) => setPassword(event.target.value)}
            required
          />
        </div>

        <br />

        {error && <p role="alert" style={{ color: "crimson" }}>{error}</p>}

        <button type="submit" disabled={submitting}>
          {submitting ? "Please wait…" : isLogin ? "Log In" : "Create Account"}
        </button>
      </form>

      <p>
        {isLogin
          ? "Don't have an account?"
          : "Already have an account?"}{" "}

        <button
          type="button"
          onClick={() => {
            setIsLogin(!isLogin);
            setError(null);
          }}
        >
          {isLogin ? "Sign Up" : "Log In"}
        </button>
      </p>
    </div>
  );
}

export default LoginPage
