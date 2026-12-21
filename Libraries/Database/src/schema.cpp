
#include "schema.h"

// Bump this and add a migration step below whenever the schema changes.
static constexpr int SchemaVersion = 3;

static int GetUserVersion(Database& db) {
	auto stmt = db.Prepare("PRAGMA user_version;");
	stmt.Step();
	return stmt.GetInt(0);
}

static void MigrateToV1(Database& db);
static void MigrateToV2(Database& db);
static void MigrateToV3(Database& db);

void InitializeSchema(Database& db) {

	int version = GetUserVersion(db);
	if (version >= SchemaVersion)
		return;

	if (version < 1)
		MigrateToV1(db);
	if (version < 2)
		MigrateToV2(db);
	if (version < 3)
		MigrateToV3(db);
}

static void MigrateToV1(Database& db) {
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
			name TEXT NOT NULL,
			description TEXT NOT NULL DEFAULT '',
			owner_id INTEGER NOT NULL REFERENCES users(id)
		);

		CREATE TABLE project_members(
			project_id INTEGER NOT NULL REFERENCES projects(id) ON DELETE CASCADE,
			project_name TEXT NOT NULL REFERENCES projects(name) ON DELETE CASCADE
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

// Board columns, per project. A task's `status` is the `key` of one of its project's columns,
// so existing tasks (status 0-3) keep working; the default four columns are created on demand
// by TaskRepository::ListColumns.
static void MigrateToV2(Database& db) {
	db.Execute(R"(
		BEGIN;

		CREATE TABLE IF NOT EXISTS board_columns(
			project_id INTEGER NOT NULL REFERENCES projects(id) ON DELETE CASCADE,
			key INTEGER NOT NULL,
			title TEXT NOT NULL,
			PRIMARY KEY(project_id, key)
		);

		PRAGMA user_version = 2;

		COMMIT;
		)");
}

// Task due dates, checklists and attachments. Due dates are "YYYY-MM-DD" text (NULL = none).
// Attachment files live on disk (named by attachment id); this table only holds their metadata.
static void MigrateToV3(Database& db) {
	db.Execute(R"(
		BEGIN;

		ALTER TABLE tasks ADD COLUMN due_date TEXT;

		CREATE TABLE IF NOT EXISTS checklist_items(
			id INTEGER PRIMARY KEY,
			task_id INTEGER NOT NULL REFERENCES tasks(id) ON DELETE CASCADE,
			text TEXT NOT NULL,
			done INTEGER NOT NULL DEFAULT 0
		);
		CREATE INDEX IF NOT EXISTS idx_checklist_task ON checklist_items(task_id);

		CREATE TABLE IF NOT EXISTS attachments(
			id INTEGER PRIMARY KEY,
			task_id INTEGER NOT NULL REFERENCES tasks(id) ON DELETE CASCADE,
			filename TEXT NOT NULL,
			mime_type TEXT NOT NULL,
			size INTEGER NOT NULL
		);
		CREATE INDEX IF NOT EXISTS idx_attachments_task ON attachments(task_id);

		PRAGMA user_version = 3;

		COMMIT;
		)");
}
