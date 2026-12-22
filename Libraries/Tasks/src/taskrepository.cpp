
#include "taskrepository.h"

// Builds a Task from the current row. Column order must match TaskColumns.
static Task ReadTask(const Statement& stmt) {
	std::optional<int> assigneeId;
	if (!stmt.IsNull(5))
		assigneeId = stmt.GetInt(5);

	return Task(
		stmt.GetInt(0),                                  // id
		stmt.GetInt(1),                                  // project_id
		stmt.GetText(2),                                 // title
		stmt.GetText(3),                                 // description
		stmt.GetInt(4),                                  // creator_id
		assigneeId,                                      // assignee_id
		static_cast<TaskStatus>(stmt.GetInt(6)),         // status
		static_cast<TaskPriority>(stmt.GetInt(7)),       // priority
		stmt.IsNull(8) ? std::nullopt : std::optional<std::string>(stmt.GetText(8)));   // due_date
}

static const char* TaskColumns = "id, project_id, title, description, creator_id, assignee_id, status, priority, due_date";

static void BindAssignee(Statement& stmt, int index, std::optional<int> assigneeId) {
	if (assigneeId)
		stmt.Bind(index, *assigneeId);
	else
		stmt.Bind(index, nullptr);
}

TaskRepository::TaskRepository(Database& db) : Db(db) {}

std::shared_ptr<Task> TaskRepository::CreateTask(int projectId, const std::string& title, const std::string& description, int creatorId, std::optional<int> assigneeId, TaskStatus status, TaskPriority priority) {
	auto stmt = Db.Prepare(R"(
		INSERT INTO tasks (project_id, title, description, creator_id, assignee_id, status, priority)
		VALUES (?, ?, ?, ?, ?, ?, ?);
	)");
	stmt.Bind(1, projectId);
	stmt.Bind(2, title);
	stmt.Bind(3, description);
	stmt.Bind(4, creatorId);
	BindAssignee(stmt, 5, assigneeId);
	stmt.Bind(6, static_cast<int>(status));
	stmt.Bind(7, static_cast<int>(priority));
	stmt.Step();

	return std::make_shared<Task>(static_cast<int>(Db.LastInsertId()), projectId, title, description, creatorId, assigneeId, status, priority);
}

void TaskRepository::UpdateTask(const Task& task) {
	auto stmt = Db.Prepare(R"(
		UPDATE tasks SET
			title = ?,
			description = ?,
			assignee_id = ?,
			status = ?,
			priority = ?,
			due_date = ?
		WHERE id = ?;
	)");
	stmt.Bind(1, task.GetTitle());
	stmt.Bind(2, task.GetDescription());
	BindAssignee(stmt, 3, task.GetAssigneeId());
	stmt.Bind(4, static_cast<int>(task.GetStatus()));
	stmt.Bind(5, static_cast<int>(task.GetPriority()));
	if (task.GetDueDate())
		stmt.Bind(6, *task.GetDueDate());
	else
		stmt.Bind(6, nullptr);
	stmt.Bind(7, task.GetId());
	stmt.Step();
}

std::shared_ptr<Task> TaskRepository::GetTask(int taskId) {
	auto stmt = Db.Prepare(std::string("SELECT ") + TaskColumns + " FROM tasks WHERE id = ?;");
	stmt.Bind(1, taskId);
	if (!stmt.Step())
		return nullptr;
	return std::make_shared<Task>(ReadTask(stmt));
}

std::vector<Task> TaskRepository::GetTasksByProjectId(int projectId) {
	auto stmt = Db.Prepare(std::string("SELECT ") + TaskColumns + " FROM tasks WHERE project_id = ? ORDER BY id;");
	stmt.Bind(1, projectId);
	std::vector<Task> tasks;
	while (stmt.Step())
		tasks.push_back(ReadTask(stmt));
	return tasks;
}

std::vector<Task> TaskRepository::GetTasksByAssigneeId(int assigneeId) {
	auto stmt = Db.Prepare(std::string("SELECT ") + TaskColumns + " FROM tasks WHERE assignee_id = ? ORDER BY id;");
	stmt.Bind(1, assigneeId);
	std::vector<Task> tasks;
	while (stmt.Step())
		tasks.push_back(ReadTask(stmt));
	return tasks;
}

void TaskRepository::AssignTask(int taskId, std::optional<int> assigneeId) {
	auto stmt = Db.Prepare("UPDATE tasks SET assignee_id = ? WHERE id = ?;");
	BindAssignee(stmt, 1, assigneeId);
	stmt.Bind(2, taskId);
	stmt.Step();
}

void TaskRepository::ChangeTaskStatus(int taskId, TaskStatus status) {
	auto stmt = Db.Prepare("UPDATE tasks SET status = ? WHERE id = ?;");
	stmt.Bind(1, static_cast<int>(status));
	stmt.Bind(2, taskId);
	stmt.Step();
}

void TaskRepository::ChangeTaskPriority(int taskId, TaskPriority priority) {
	auto stmt = Db.Prepare("UPDATE tasks SET priority = ? WHERE id = ?;");
	stmt.Bind(1, static_cast<int>(priority));
	stmt.Bind(2, taskId);
	stmt.Step();
}

void TaskRepository::RemoveTask(int taskId) {
	auto stmt = Db.Prepare("DELETE FROM tasks WHERE id = ?;");
	stmt.Bind(1, taskId);
	stmt.Step();
}

std::vector<BoardColumn> TaskRepository::ListColumns(int projectId) {
	auto read = [&]() {
		auto stmt = Db.Prepare("SELECT key, title FROM board_columns WHERE project_id = ? ORDER BY key;");
		stmt.Bind(1, projectId);
		std::vector<BoardColumn> columns;
		while (stmt.Step())
			columns.push_back({ stmt.GetInt(0), stmt.GetText(1) });
		return columns;
	};

	auto columns = read();
	if (!columns.empty())
		return columns;

	// First visit: seed the defaults. The keys match the old fixed statuses, so tasks created
	// before columns existed land in the right column.
	static const char* defaults[] = { "To Do", "In Progress", "In Review", "Done" };
	for (int key = 0; key < 4; ++key) {
		auto stmt = Db.Prepare("INSERT OR IGNORE INTO board_columns (project_id, key, title) VALUES (?, ?, ?);");
		stmt.Bind(1, projectId);
		stmt.Bind(2, key);
		stmt.Bind(3, std::string(defaults[key]));
		stmt.Step();
	}
	return read();
}

BoardColumn TaskRepository::CreateColumn(int projectId, const std::string& title) {
	const auto existing = ListColumns(projectId); // also makes sure the defaults exist
	const int key = existing.empty() ? 0 : existing.back().key + 1; // ListColumns is ordered by key

	auto stmt = Db.Prepare("INSERT INTO board_columns (project_id, key, title) VALUES (?, ?, ?);");
	stmt.Bind(1, projectId);
	stmt.Bind(2, key);
	stmt.Bind(3, title);
	stmt.Step();
	return { key, title };
}

bool TaskRepository::RenameColumn(int projectId, int key, const std::string& title) {
	auto stmt = Db.Prepare("UPDATE board_columns SET title = ? WHERE project_id = ? AND key = ?;");
	stmt.Bind(1, title);
	stmt.Bind(2, projectId);
	stmt.Bind(3, key);
	stmt.Step();
	return Db.Changes() > 0;
}

bool TaskRepository::RemoveColumn(int projectId, int key) {
	Db.Execute("BEGIN;");
	try {
		auto tasksStmt = Db.Prepare("DELETE FROM tasks WHERE project_id = ? AND status = ?;");
		tasksStmt.Bind(1, projectId);
		tasksStmt.Bind(2, key);
		tasksStmt.Step();

		auto stmt = Db.Prepare("DELETE FROM board_columns WHERE project_id = ? AND key = ?;");
		stmt.Bind(1, projectId);
		stmt.Bind(2, key);
		stmt.Step();
		const bool removed = Db.Changes() > 0;
		Db.Execute("COMMIT;");
		return removed;
	}
	catch (...) {
		Db.Execute("ROLLBACK;");
		throw;
	}
}

std::vector<ChecklistItem> TaskRepository::ListChecklist(int taskId) {
	auto stmt = Db.Prepare("SELECT id, task_id, text, done FROM checklist_items WHERE task_id = ? ORDER BY id;");
	stmt.Bind(1, taskId);
	std::vector<ChecklistItem> items;
	while (stmt.Step())
		items.push_back({ stmt.GetInt(0), stmt.GetInt(1), stmt.GetText(2), stmt.GetInt(3) != 0 });
	return items;
}

ChecklistItem TaskRepository::AddChecklistItem(int taskId, const std::string& text) {
	auto stmt = Db.Prepare("INSERT INTO checklist_items (task_id, text, done) VALUES (?, ?, 0);");
	stmt.Bind(1, taskId);
	stmt.Bind(2, text);
	stmt.Step();
	return { static_cast<int>(Db.LastInsertId()), taskId, text, false };
}

bool TaskRepository::UpdateChecklistItem(int taskId, int itemId, const std::string& text, bool done) {
	auto stmt = Db.Prepare("UPDATE checklist_items SET text = ?, done = ? WHERE id = ? AND task_id = ?;");
	stmt.Bind(1, text);
	stmt.Bind(2, done ? 1 : 0);
	stmt.Bind(3, itemId);
	stmt.Bind(4, taskId);
	stmt.Step();
	return Db.Changes() > 0;
}

bool TaskRepository::RemoveChecklistItem(int taskId, int itemId) {
	auto stmt = Db.Prepare("DELETE FROM checklist_items WHERE id = ? AND task_id = ?;");
	stmt.Bind(1, itemId);
	stmt.Bind(2, taskId);
	stmt.Step();
	return Db.Changes() > 0;
}

static Attachment ReadAttachment(const Statement& stmt) {
	return { stmt.GetInt(0), stmt.GetInt(1), stmt.GetText(2), stmt.GetText(3), stmt.GetInt64(4) };
}

std::vector<Attachment> TaskRepository::ListAttachments(int taskId) {
	auto stmt = Db.Prepare("SELECT id, task_id, filename, mime_type, size FROM attachments WHERE task_id = ? ORDER BY id;");
	stmt.Bind(1, taskId);
	std::vector<Attachment> list;
	while (stmt.Step())
		list.push_back(ReadAttachment(stmt));
	return list;
}

Attachment TaskRepository::AddAttachment(int taskId, const std::string& filename, const std::string& mimeType, long long size) {
	auto stmt = Db.Prepare("INSERT INTO attachments (task_id, filename, mime_type, size) VALUES (?, ?, ?, ?);");
	stmt.Bind(1, taskId);
	stmt.Bind(2, filename);
	stmt.Bind(3, mimeType);
	stmt.Bind(4, static_cast<int64_t>(size));
	stmt.Step();
	return { static_cast<int>(Db.LastInsertId()), taskId, filename, mimeType, size };
}

std::optional<Attachment> TaskRepository::GetAttachment(int taskId, int attachmentId) {
	auto stmt = Db.Prepare("SELECT id, task_id, filename, mime_type, size FROM attachments WHERE id = ? AND task_id = ?;");
	stmt.Bind(1, attachmentId);
	stmt.Bind(2, taskId);
	if (!stmt.Step())
		return std::nullopt;
	return ReadAttachment(stmt);
}

bool TaskRepository::RemoveAttachment(int taskId, int attachmentId) {
	auto stmt = Db.Prepare("DELETE FROM attachments WHERE id = ? AND task_id = ?;");
	stmt.Bind(1, attachmentId);
	stmt.Bind(2, taskId);
	stmt.Step();
	return Db.Changes() > 0;
}
