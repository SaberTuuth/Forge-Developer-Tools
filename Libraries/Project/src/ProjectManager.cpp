
#include "ProjectManager.h"

ProjectManager::ProjectManager(ProjectRepository& repo)
	: m_Repo(repo)
{
}

std::shared_ptr<Project> ProjectManager::Find(int projectId) {
	auto it = projects.find(projectId);
	if (it != projects.end()) {
		return it->second;
	}

	auto project = m_Repo.Load(projectId);
	if (project) {
		projects[projectId] = project;
	}
	return project;
}

std::shared_ptr<Project> ProjectManager::CreateProject(const std::string& name, const std::string& description, int ownerId) {
	std::lock_guard<std::mutex> lock(mtx);
	auto project = m_Repo.Create(name, description, ownerId);
	projects[project->GetId()] = project;
	return project;
}

std::shared_ptr<Project> ProjectManager::UpdateProject(int projectId, const std::string& name, const std::string& description, int requesterId) {
	std::lock_guard<std::mutex> lock(mtx);
	auto project = Find(projectId);
	if (!project || !project->hasMember(requesterId)) {
		return nullptr;
	}
	// Write a copy first so a failed save (e.g. duplicate name) leaves the cached project unchanged.
	Project updated = *project;
	updated.SetName(name);
	updated.SetDescription(description);
	m_Repo.Update(updated);
	project->SetName(name);
	project->SetDescription(description);
	return project;
}

bool ProjectManager::RemoveProject(int projectId, int requesterId) {
	std::lock_guard<std::mutex> lock(mtx);
	auto project = Find(projectId);
	if (!project || project->GetOwnerId() != requesterId) {
		return false;
	}
	m_Repo.Remove(projectId);
	projects.erase(projectId);
	return true;
}

bool ProjectManager::AddMember(int projectId, int userId, int requesterId) {
	std::lock_guard<std::mutex> lock(mtx);
	auto project = Find(projectId);
	if (!project || project->GetOwnerId() != requesterId) {
		return false;
	}
	m_Repo.AddMember(projectId, userId);
	project->AddMember(userId);
	return true;
}

bool ProjectManager::RemoveMember(int projectId, int userId, int requesterId) {
	std::lock_guard<std::mutex> lock(mtx);
	auto project = Find(projectId);
	// The owner can remove anyone; a member can only remove themselves (leave). The owner can't be removed.
	if (!project || userId == project->GetOwnerId() || !project->hasMember(userId)
		|| (requesterId != project->GetOwnerId() && requesterId != userId)) {
		return false;
	}
	m_Repo.RemoveMember(projectId, userId);
	project->RemoveMember(userId);
	return true;
}

std::vector<std::shared_ptr<Project>> ProjectManager::ListForUser(int userId) {
	std::lock_guard<std::mutex> lock(mtx);
	auto userProjects = m_Repo.LoadForUser(userId);
	for (auto& project : userProjects) {
		// reuse the cached object so everyone shares one instance per project
		auto it = projects.find(project->GetId());
		if (it != projects.end())
			project = it->second;
		else
			projects[project->GetId()] = project;
	}
	return userProjects;
}

std::shared_ptr<Project> ProjectManager::GetProject(int projectId) {
	std::lock_guard<std::mutex> lock(mtx);
	return Find(projectId);
}
