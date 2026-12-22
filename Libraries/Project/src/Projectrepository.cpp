
#include "Projectrepository.h"

ProjectRepository::ProjectRepository(Database& db) : Db(db)
{
}

std::shared_ptr<Project> ProjectRepository::Create(const std::string& name, const std::string& description, int ownerId)
{
	// project row + owner membership are written together, or not at all
	Db.Execute("BEGIN;");
	try
	{
		auto stmt = Db.Prepare(R"(
			INSERT INTO projects (name, description, owner_id)
			VALUES (?, ?, ?);
		)");
		stmt.Bind(1, name);
		stmt.Bind(2, description);
		stmt.Bind(3, ownerId);
		stmt.Step(); // throws DatabaseError on UNIQUE violation

		int id = static_cast<int>(Db.LastInsertId());
		AddMember(id, ownerId);
		Db.Execute("COMMIT;");
		return std::make_shared<Project>(id, name, description, ownerId);
	}
	catch (...)
	{
		Db.Execute("ROLLBACK;");
		throw;
	}
}

void ProjectRepository::Update(const Project& project)
{
	auto stmt = Db.Prepare(R"(
		UPDATE projects SET
			name = ?,
			description = ?
		WHERE id = ?;
	)");
	stmt.Bind(1, project.GetName());
	stmt.Bind(2, project.GetDescription());
	stmt.Bind(3, project.GetId());
	stmt.Step();
}

std::shared_ptr<Project> ProjectRepository::Load(int id)
{
	auto stmt = Db.Prepare(R"(
		SELECT id, name, description, owner_id
		FROM projects
		WHERE id = ?;
	)");
	stmt.Bind(1, id);
	if (!stmt.Step())
		return nullptr; // not found
	return ReadProject(stmt);
}

std::shared_ptr<Project> ProjectRepository::LoadByName(const std::string& name)
{
	auto stmt = Db.Prepare(R"(
		SELECT id, name, description, owner_id
		FROM projects
		WHERE name = ?;
	)");
	stmt.Bind(1, name);
	if (!stmt.Step())
		return nullptr; // not found
	return ReadProject(stmt);
}

std::vector<std::shared_ptr<Project>> ProjectRepository::LoadAll()
{
	auto stmt = Db.Prepare(R"(
		SELECT id, name, description, owner_id
		FROM projects
		ORDER BY id;
	)");
	std::vector<std::shared_ptr<Project>> projects;
	while (stmt.Step())
	{
		projects.push_back(ReadProject(stmt));
	}
	return projects;
}

std::vector<std::shared_ptr<Project>> ProjectRepository::LoadForUser(int userId)
{
	auto stmt = Db.Prepare(R"(
		SELECT p.id, p.name, p.description, p.owner_id
		FROM projects p
		JOIN project_members m ON m.project_id = p.id
		WHERE m.user_id = ?
		ORDER BY p.id;
	)");
	stmt.Bind(1, userId);
	std::vector<std::shared_ptr<Project>> projects;
	while (stmt.Step())
	{
		projects.push_back(ReadProject(stmt));
	}
	return projects;
}

void ProjectRepository::Remove(int id)
{
	// project_members and tasks rows are removed by ON DELETE CASCADE
	auto stmt = Db.Prepare(R"(
		DELETE FROM projects
		WHERE id = ?;
	)");
	stmt.Bind(1, id);
	stmt.Step();
}

void ProjectRepository::AddMember(int projectId, int userId)
{
	auto stmt = Db.Prepare(R"(
		INSERT OR IGNORE INTO project_members (project_id, user_id)
		VALUES (?, ?);
	)");
	stmt.Bind(1, projectId);
	stmt.Bind(2, userId);
	stmt.Step();
}

void ProjectRepository::RemoveMember(int projectId, int userId)
{
	// membership removal and unassigning their tasks happen together, or not at all
	Db.Execute("BEGIN;");
	try
	{
		auto unassign = Db.Prepare(R"(
			UPDATE tasks SET assignee_id = NULL
			WHERE project_id = ? AND assignee_id = ?;
		)");
		unassign.Bind(1, projectId);
		unassign.Bind(2, userId);
		unassign.Step();

		auto stmt = Db.Prepare(R"(
			DELETE FROM project_members
			WHERE project_id = ? AND user_id = ?;
		)");
		stmt.Bind(1, projectId);
		stmt.Bind(2, userId);
		stmt.Step();
		Db.Execute("COMMIT;");
	}
	catch (...)
	{
		Db.Execute("ROLLBACK;");
		throw;
	}
}

// Builds a Project from the current row (column order: id, name, description, owner_id)
// and fills in its members from project_members.
std::shared_ptr<Project> ProjectRepository::ReadProject(const Statement& stmt)
{
	auto project = std::make_shared<Project>(
		stmt.GetInt(0), // id
		stmt.GetText(1), // name
		stmt.GetText(2), // description
		stmt.GetInt(3)   // owner_id
	);

	auto members = Db.Prepare("SELECT user_id FROM project_members WHERE project_id = ?;");
	members.Bind(1, project->GetId());
	while (members.Step())
	{
		project->AddMember(members.GetInt(0));
	}
	return project;
}
