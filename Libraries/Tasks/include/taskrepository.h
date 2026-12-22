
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

struct ChecklistItem {
	int id;
	int taskId;
	std::string text;
	bool done;
};

// Metadata of an uploaded file; the bytes are stored on disk by the caller, named by `id`.
struct Attachment {
	int id;
	int taskId;
	std::string filename;
	std::string mimeType;
	long long size;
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
	// Deletes the column and every task in it. Returns false if there is no such column.
	bool RemoveColumn(int projectId, int key);

	// Checklist items of a task, in the order they were added. Item calls return false if the
	// task has no item with that id.
	std::vector<ChecklistItem> ListChecklist(int taskId);
	ChecklistItem AddChecklistItem(int taskId, const std::string& text);
	bool UpdateChecklistItem(int taskId, int itemId, const std::string& text, bool done);
	bool RemoveChecklistItem(int taskId, int itemId);

	std::vector<Attachment> ListAttachments(int taskId);
	Attachment AddAttachment(int taskId, const std::string& filename, const std::string& mimeType, long long size);
	std::optional<Attachment> GetAttachment(int taskId, int attachmentId);
	bool RemoveAttachment(int taskId, int attachmentId);

private:
	Database& Db;
};
