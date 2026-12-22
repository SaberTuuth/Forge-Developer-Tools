#include "database.h"
#include "schema.h"
#include "userrepository.h"
#include "Projectrepository.h"
#include "ProjectManager.h"
#include "taskrepository.h"

#include <iostream>

static int g_Failures = 0;

#define CHECK(cond)                                                              \
	do                                                                           \
	{                                                                            \
		if (!(cond))                                                             \
		{                                                                        \
			std::cerr << __FILE__ << ":" << __LINE__ << " CHECK failed: " #cond "\n"; \
			++g_Failures;                                                        \
		}                                                                        \
	} while (0)

static void TestSchemaIsIdempotent()
{
	Database db(":memory:");
	InitializeSchema(db);
	InitializeSchema(db); // second run must be a no-op
	auto stmt = db.Prepare("PRAGMA user_version;");
	CHECK(stmt.Step());
	CHECK(stmt.GetInt(0) == 3);
}

static void TestProjects()
{
	Database db(":memory:");
	InitializeSchema(db);
	UserRepository users(db);
	ProjectRepository repo(db);
	ProjectManager manager(repo);

	auto alice = users.Create("alice", "alice@example.com", "pw");
	auto bob = users.Create("bob", "bob@example.com", "pw");

	auto project = manager.CreateProject("Forge", "Dev tools", alice->GetId());
	CHECK(project->GetId() > 0);
	CHECK(project->hasMember(alice->GetId()));

	// Reload straight from the DB: owner membership was persisted
	auto loaded = repo.Load(project->GetId());
	CHECK(loaded);
	CHECK(loaded->GetName() == "Forge");
	CHECK(loaded->GetDescription() == "Dev tools");
	CHECK(loaded->GetOwnerId() == alice->GetId());
	CHECK(loaded->hasMember(alice->GetId()));

	// Duplicate name is rejected and leaves no half-written rows
	bool threw = false;
	try { repo.Create("Forge", "", bob->GetId()); }
	catch (const DatabaseError&) { threw = true; }
	CHECK(threw);
	CHECK(repo.LoadForUser(bob->GetId()).empty());

	CHECK(!manager.AddMember(project->GetId(), bob->GetId(), bob->GetId())); // not a member yet
	CHECK(manager.AddMember(project->GetId(), bob->GetId(), alice->GetId()));
	CHECK(repo.LoadForUser(bob->GetId()).size() == 1);
	CHECK(manager.ListForUser(bob->GetId()).size() == 1);

	// Only the owner manages members; a member can't add others or remove anyone but themselves
	auto carol = users.Create("carol", "carol@example.com", "pw");
	CHECK(!manager.AddMember(project->GetId(), carol->GetId(), bob->GetId()));
	CHECK(manager.AddMember(project->GetId(), carol->GetId(), alice->GetId()));
	CHECK(!manager.RemoveMember(project->GetId(), carol->GetId(), bob->GetId()));
	CHECK(manager.RemoveMember(project->GetId(), carol->GetId(), carol->GetId())); // carol leaves
	CHECK(!manager.RemoveMember(project->GetId(), carol->GetId(), alice->GetId())); // no longer a member
	CHECK(!manager.RemoveMember(project->GetId(), alice->GetId(), alice->GetId())); // owner can't be removed
	CHECK(!manager.RemoveMember(project->GetId(), alice->GetId(), bob->GetId()));

	// Removing a member unassigns their tasks in that project
	TaskRepository taskRepo(db);
	auto task = taskRepo.CreateTask(project->GetId(), "Do it", "", alice->GetId());
	taskRepo.AssignTask(task->GetId(), bob->GetId());
	CHECK(taskRepo.GetTask(task->GetId())->GetAssigneeId() == bob->GetId());

	CHECK(!manager.RemoveProject(project->GetId(), bob->GetId())); // owner only
	CHECK(manager.RemoveMember(project->GetId(), bob->GetId(), alice->GetId()));
	CHECK(repo.LoadForUser(bob->GetId()).empty());
	CHECK(!taskRepo.GetTask(task->GetId())->GetAssigneeId());

	CHECK(manager.RemoveProject(project->GetId(), alice->GetId()));
	CHECK(!repo.Load(project->GetId()));
	CHECK(!manager.GetProject(project->GetId()));
}

static void TestTasks()
{
	Database db(":memory:");
	InitializeSchema(db);
	UserRepository users(db);
	ProjectRepository projects(db);
	TaskRepository tasks(db);

	auto alice = users.Create("alice", "alice@example.com", "pw");
	auto project = projects.Create("Forge", "", alice->GetId());

	auto task = tasks.CreateTask(project->GetId(), "Write repo", "SQL", alice->GetId());
	CHECK(task->GetId() > 0);

	auto loaded = tasks.GetTask(task->GetId());
	CHECK(loaded);
	CHECK(loaded->GetTitle() == "Write repo");
	CHECK(!loaded->GetAssigneeId());
	CHECK(loaded->GetStatus() == TaskStatus::Todo);
	CHECK(loaded->GetPriority() == TaskPriority::Medium);

	tasks.AssignTask(task->GetId(), alice->GetId());
	tasks.ChangeTaskStatus(task->GetId(), TaskStatus::InProgress);
	tasks.ChangeTaskPriority(task->GetId(), TaskPriority::Critical);

	auto mine = tasks.GetTasksByAssigneeId(alice->GetId());
	CHECK(mine.size() == 1);
	CHECK(mine[0].GetStatus() == TaskStatus::InProgress);
	CHECK(mine[0].GetPriority() == TaskPriority::Critical);
	CHECK(tasks.GetTasksByProjectId(project->GetId()).size() == 1);

	tasks.AssignTask(task->GetId(), std::nullopt);
	CHECK(!tasks.GetTask(task->GetId())->GetAssigneeId());

	// Deleting the project cascades to its tasks
	projects.Remove(project->GetId());
	CHECK(!tasks.GetTask(task->GetId()));
}

int main()
{
	try
	{
		TestSchemaIsIdempotent();
		TestProjects();
		TestTasks();
	}
	catch (const std::exception& e)
	{
		std::cerr << "Unexpected exception: " << e.what() << "\n";
		return 1;
	}

	if (g_Failures == 0)
	{
		std::cout << "All repository tests passed\n";
		return 0;
	}
	std::cerr << g_Failures << " check(s) failed\n";
	return 1;
}
