
#pragma once

#include <vector>
#include "task.h"
#include "database.h"
#include <memory>

// One column on a project's board. A task is in the column whose `key` equals its status.
struct BoardColumn {
	int key;
	std::string title;
};

class TaskRepository {

public:
	explicit TaskRepository(Database& db);
	// Inserts a new task and returns it with the database-assigned id.
	// Throws DatabaseError if the project, creator or assignee doesn't exist (foreign keys).
	std::shared_ptr<Task> CreateTask(int projectId, const std::string& title, const std::string& description, int creatorId, std::optional<int> assigneeId = std::nullopt, TaskStatus status = TaskStatus::Todo, TaskPriority priority = TaskPriority::Medium);
	void UpdateTask(const Task& task);
	std::shared_ptr<Task> GetTask(int taskId); // nullptr if not found
	std::vector<Task> GetTasksByProjectId(int projectId);
	std::vector<Task> GetTasksByAssigneeId(int assigneeId);
	void AssignTask(int taskId, std::optional<int> assigneeId); // nullopt unassigns
	void ChangeTaskStatus(int taskId, TaskStatus status);
	void ChangeTaskPriority(int taskId, TaskPriority priority);
	void RemoveTask(int taskId);

	// Columns of a project in display order. A project with none yet gets the default
	// To Do / In Progress / In Review / Done (keys 0-3), so this never returns an empty list
	// for an existing project.
	std::vector<BoardColumn> ListColumns(int projectId);
	// Appends a column with the next free key. Throws DatabaseError if the project doesn't exist.
	BoardColumn CreateColumn(int projectId, const std::string& title);
	// Returns false if the project has no column with that key.
	bool RenameColumn(int projectId, int key, const std::string& title);

private:
	Database& Db;
};
