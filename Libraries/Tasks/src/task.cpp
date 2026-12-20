
#include "task.h"
#include <utility>

Task::Task(int id, int projectId, const std::string& title, const std::string& description, int creatorId, std::optional<int> assigneeId, TaskStatus status, TaskPriority priority, std::optional<std::string> dueDate)
	: id(id), projectId(projectId), title(title), description(description), creatorId(creatorId), assigneeId(assigneeId), status(status), priority(priority), dueDate(std::move(dueDate)) {
}

int Task::GetId() const {
	return id;
}

int Task::GetProjectId() const {
	return projectId;
}

const std::string& Task::GetTitle() const {
	return title;
}

const std::string& Task::GetDescription() const {
	return description;
}

int Task::GetCreatorId() const {
	return creatorId;
}

std::optional<int> Task::GetAssigneeId() const {
	return assigneeId;
}

TaskStatus Task::GetStatus() const {
	return status;
}

TaskPriority Task::GetPriority() const {
	return priority;
}

const std::optional<std::string>& Task::GetDueDate() const {
	return dueDate;
}

