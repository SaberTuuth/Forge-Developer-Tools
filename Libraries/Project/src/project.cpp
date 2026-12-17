#include "project.h"

Project::Project(int id, const std::string& name, const std::string& description, int ownerId)
: id(id), name(name), description(description), ownerId(ownerId) {
	memberIds.insert(ownerId); // Owner is also a member
}

bool Project::hasMember(int userId) const {
	return memberIds.count(userId) > 0;
}

void Project::AddMember(int userId) {
	memberIds.insert(userId);
}

void Project::RemoveMember(int userId) {
	if (userId != ownerId) // the owner can't be removed
		memberIds.erase(userId);
}

const std::unordered_set<int>& Project::getMemberIds() const {
	return memberIds;
}

const std::string& Project::GetName() const {
	return name;
}

const std::string& Project::GetDescription() const {
	return description;
}

void Project::SetName(const std::string& newName) {
	name = newName;
}

void Project::SetDescription(const std::string& newDescription) {
	description = newDescription;
}

int Project::GetId() const {
	return id;
}

int Project::GetOwnerId() const {
	return ownerId;
}

const std::vector<int>& Project::GetTaskIds() const {
	return taskIds;
}
