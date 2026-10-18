
#include "schema.h"

// Bump this and add a migration step below whenever the schema changes.
static constexpr int SchemaVersion = 1;

static int GetUserVersion(Database& db) {
	auto stmt = db.Prepare("PRAGMA user_version;");
	stmt.Step();
	return stmt.GetInt(0);
}

void InitializeSchema(Database& db) {

	int version = GetUserVersion(db);
	if (version >= SchemaVersion)
		return;

	db.Execute(R"(
		BEGIN;

		CREATE TABLE IF NOT EXISTS users(
			id INTEGER PRIMARY KEY,
			username TEXT NOT NULL UNIQUE,
			email TEXT NOT NULL UNIQUE,
			password_hash TEXT NOT NULL,
			display_name TEXT,
			created_at INTEGER NOT NULL,
			last_login_at INTEGER
		);

		-- v0 databases had projects(key, ...) with no description; rebuild the project tables.
		DROP TABLE IF EXISTS tasks;
		DROP TABLE IF EXISTS project_members;
		DROP TABLE IF EXISTS projects;

		CREATE TABLE projects(
			id INTEGER PRIMARY KEY,
			name TEXT NOT NULL UNIQUE,
			description TEXT NOT NULL DEFAULT '',
			owner_id INTEGER NOT NULL REFERENCES users(id)
		);

		CREATE TABLE project_members(
			project_id INTEGER NOT NULL REFERENCES projects(id) ON DELETE CASCADE,
			user_id INTEGER NOT NULL REFERENCES users(id) ON DELETE CASCADE,
			PRIMARY KEY(project_id, user_id)
		);

		CREATE TABLE tasks(
			id INTEGER PRIMARY KEY,
			project_id INTEGER NOT NULL REFERENCES projects(id) ON DELETE CASCADE,
			title TEXT NOT NULL,
			description TEXT NOT NULL DEFAULT '',
			creator_id INTEGER NOT NULL REFERENCES users(id),
			assignee_id INTEGER REFERENCES users(id) ON DELETE SET NULL,
			status INTEGER NOT NULL DEFAULT 0,
			priority INTEGER NOT NULL DEFAULT 1
		);

		CREATE INDEX IF NOT EXISTS idx_tasks_project ON tasks(project_id);
		CREATE INDEX IF NOT EXISTS idx_tasks_assignee ON tasks(assignee_id);
		CREATE INDEX IF NOT EXISTS idx_members_user ON project_members(user_id);

		PRAGMA user_version = 1;

		COMMIT;
		)");
}
