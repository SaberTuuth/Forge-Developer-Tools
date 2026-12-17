#pragma once

#include <string>
#include <unordered_set>
#include <vector>

class Project {

    int id;
    std::string name;
    std::string description;
    int ownerId;
    std::unordered_set<int> memberIds;
	std::vector<int> taskIds;

public:
    // id comes from the database (see ProjectRepository::Create / Load)
    Project(int id, const std::string& name, const std::string& description, int ownerId);
    bool hasMember(int userId) const;
    void AddMember(int userId);
    void RemoveMember(int userId);
    const std::unordered_set<int>& getMemberIds() const;
	const std::string& GetName() const;
    const std::string& GetDescription() const;
    void SetName(const std::string& newName);
    void SetDescription(const std::string& newDescription);
	int GetId() const;
	int GetOwnerId() const;
	const std::vector<int>& GetTaskIds() const;
};
