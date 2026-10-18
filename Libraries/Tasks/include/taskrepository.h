
#pragma once

#include <vector>
#include "task.h"
#include "database.h"
#include <memory>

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

private:
	Database& Db;
};
