
#pragma once

#include <string>
#include <unordered_map>
#include <vector>
#include <mutex>
#include <memory>
#include "project.h"
#include "Projectrepository.h"

class ProjectManager {

public:
    explicit ProjectManager(ProjectRepository& repo);

    // Throws DatabaseError if the name is already taken.
    std::shared_ptr<Project> CreateProject(const std::string& name, const std::string& description, int ownerId);
    // Any member can edit. Returns nullptr if the project doesn't exist or the requester isn't a
    // member. Throws DatabaseError (cache untouched) if the name is already taken.
    std::shared_ptr<Project> UpdateProject(int projectId, const std::string& name, const std::string& description, int requesterId);
    bool RemoveProject(int projectId, int requesterId);          // owner only
    bool AddMember(int projectId, int userId, int requesterId);  // owner only
    // Owner can remove anyone but themselves; a member can remove only themselves. Their tasks in
    // the project become unassigned. Returns false if not allowed or userId isn't a member.
    bool RemoveMember(int projectId, int userId, int requesterId);
    std::vector<std::shared_ptr<Project>> ListForUser(int userId);
    std::shared_ptr<Project> GetProject(int projectId);

private:
    // Returns the cached project, loading it from the repository on a miss. Caller must hold mtx.
    std::shared_ptr<Project> Find(int projectId);

    std::unordered_map<int, std::shared_ptr<Project>> projects;
    std::mutex mtx;
	ProjectRepository& m_Repo;
};
