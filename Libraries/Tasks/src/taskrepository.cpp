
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
		static_cast<TaskPriority>(stmt.GetInt(7)));      // priority
}

static const char* TaskColumns = "id, project_id, title, description, creator_id, assignee_id, status, priority";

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
			priority = ?
		WHERE id = ?;
	)");
	stmt.Bind(1, task.GetTitle());
	stmt.Bind(2, task.GetDescription());
	BindAssignee(stmt, 3, task.GetAssigneeId());
	stmt.Bind(4, static_cast<int>(task.GetStatus()));
	stmt.Bind(5, static_cast<int>(task.GetPriority()));
	stmt.Bind(6, task.GetId());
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
