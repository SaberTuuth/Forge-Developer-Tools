
#pragma once

#include <string>
#include <optional>

enum class TaskStatus { 
	Todo,
	InProgress,
	InReview, 
	Done
};

enum class TaskPriority { 
	Low, 
	Medium,
	High, 
	Critical 
};

class Task {

private:

	int id;
	int projectId;
	std::string title;
	std::string description;
	int creatorId;
	std::optional<int> assigneeId;
	TaskStatus status = TaskStatus::Todo;
	TaskPriority priority = TaskPriority::Medium;

public:

	Task(int id, int projectId, const std::string& title, const std::string& description, int creatorId, std::optional<int> assigneeId = std::nullopt, TaskStatus status = TaskStatus::Todo, TaskPriority priority = TaskPriority::Medium);
	int GetId() const;
	int GetProjectId() const;
	const std::string& GetTitle() const;
	const std::string& GetDescription() const;
	int GetCreatorId() const;
	std::optional<int> GetAssigneeId() const;
	TaskStatus GetStatus() const;
	TaskPriority GetPriority() const;
};