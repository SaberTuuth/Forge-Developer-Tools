
#pragma once

#include <memory>
#include <string>
#include <vector>
#include "database.h"
#include "project.h"

class ProjectRepository {

public:
	explicit ProjectRepository(Database& db);
	// Inserts a new project (and its owner as a member) and returns it with the database-assigned id.
	// Throws DatabaseError if the project name is already taken.
	std::shared_ptr<Project> Create(const std::string& name, const std::string& description, int ownerId);
	void Update(const Project& project);
	std::shared_ptr<Project> Load(int id);
	std::shared_ptr<Project> LoadByName(const std::string& name);
	std::vector<std::shared_ptr<Project>> LoadAll();
	// Every project the user is a member of (owners are members too).
	std::vector<std::shared_ptr<Project>> LoadForUser(int userId);
	void Remove(int id);

	void AddMember(int projectId, int userId);
	void RemoveMember(int projectId, int userId);

private:
	std::shared_ptr<Project> ReadProject(const Statement& stmt);
	Database& Db;
};
