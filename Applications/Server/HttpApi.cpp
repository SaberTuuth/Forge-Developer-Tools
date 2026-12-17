#include "HttpApi.h"

#include <chrono>
#include <climits>
#include <iostream>
#include <memory>
#include <string>
#include <unordered_map>

#include <httplib.h>
#include <nlohmann/json.hpp>

#include "database.h"
#include "passwordhasher.h"
#include "ProjectManager.h"
#include "Projectrepository.h"
#include "task.h"
#include "taskrepository.h"
#include "user.h"
#include "usermanager.h"
#include "userrepository.h"

using json = nlohmann::json;

namespace
{
    // Shape must match `User` in Applications/Web/src/types.ts. Never include the password hash.
    json ToJson(const User& user)
    {
        return {
            { "id", user.GetId() },
            { "username", user.GetUsername() },
            { "displayName", user.GetDisplayName() },
        };
    }

    // Shape must match `Project` in Applications/Web/src/types.ts.
    json ToJson(const Project& project)
    {
        json members = json::array();
        for (int id : project.getMemberIds())
        {
            members.push_back(id);
        }
        return {
            { "id", project.GetId() },
            { "name", project.GetName() },
            { "description", project.GetDescription() },
            { "ownerId", project.GetOwnerId() },
            { "memberIds", members },
        };
    }

    // Shape must match `Task` in Applications/Web/src/types.ts. Enums are sent as integers.
    json ToJson(const Task& task)
    {
        const auto assignee = task.GetAssigneeId();
        return {
            { "id", task.GetId() },
            { "projectId", task.GetProjectId() },
            { "title", task.GetTitle() },
            { "description", task.GetDescription() },
            { "creatorId", task.GetCreatorId() },
            { "assigneeId", assignee ? json(*assignee) : json(nullptr) },
            { "status", static_cast<int>(task.GetStatus()) },
            { "priority", static_cast<int>(task.GetPriority()) },
        };
    }

    // Shape must match `BoardColumn` in Applications/Web/src/types.ts.
    json ToJson(const BoardColumn& column)
    {
        return { { "key", column.key }, { "title", column.title } };
    }

    constexpr size_t MaxTaskTitleLength = 200;
    constexpr size_t MaxColumnTitleLength = 100;

    std::string Trim(const std::string& text)
    {
        const char* spaces = " \t\r\n";
        const auto first = text.find_first_not_of(spaces);
        if (first == std::string::npos) return {};
        const auto last = text.find_last_not_of(spaces);
        return text.substr(first, last - first + 1);
    }

    // Reads an optional integer field in [0, max]. Missing -> fallback. Present but wrong type
    // or out of range -> returns false so the caller can send a 400.
    bool GetEnumField(const json& body, const char* key, int max, int fallback, int& out)
    {
        auto it = body.find(key);
        if (it == body.end() || it->is_null())
        {
            out = fallback;
            return true;
        }
        if (!it->is_number_integer()) return false;
        const auto value = it->get<long long>();
        if (value < 0 || value > max) return false;
        out = static_cast<int>(value);
        return true;
    }

    void SendJson(httplib::Response& res, int status, const json& body)
    {
        res.status = status;
        res.set_content(body.dump(), "application/json");
    }

    void SendError(httplib::Response& res, int status, const std::string& message)
    {
        res.status = status;
        res.set_content(message, "text/plain");
    }

    // Returns the token from "Authorization: Bearer <token>", or an empty string.
    std::string BearerToken(const httplib::Request& req)
    {
        const std::string header = req.get_header_value("Authorization");
        const std::string prefix = "Bearer ";
        if (header.rfind(prefix, 0) != 0)
        {
            return {};
        }
        return header.substr(prefix.size());
    }

    // Parses the request body as a JSON object; returns false (and sends 400) if it isn't one.
    bool ParseBody(const httplib::Request& req, httplib::Response& res, json& out)
    {
        out = json::parse(req.body, nullptr, false);
        if (out.is_discarded() || !out.is_object())
        {
            SendError(res, 400, "Request body must be a JSON object.");
            return false;
        }
        return true;
    }

    std::string GetString(const json& body, const char* key)
    {
        auto it = body.find(key);
        return (it != body.end() && it->is_string()) ? it->get<std::string>() : std::string{};
    }
}

void RunHttpApi(const std::string& dbPath, uint16_t port)
{
    try
    {
        Database database(dbPath);
        UserRepository repository(database);
        UserManager users(repository);
        ProjectRepository projectRepository(database);
        ProjectManager projects(projectRepository);
        TaskRepository tasks(database);

        // token -> user id. In memory only, so restarting the server logs everyone out.
        std::unordered_map<std::string, int> sessions;

        httplib::Server server;

        // One worker thread: the Database connection, UserManager cache and sessions map
        // above are only ever touched from that thread, so no locking is needed.
        server.new_task_queue = [] { return new httplib::ThreadPool(1); };

        auto createSession = [&](const User& user) {
            std::string token = GenerateSecureToken();
            sessions[token] = user.GetId();
            return json{ { "token", token }, { "user", ToJson(user) } };
        };

        auto currentUser = [&](const httplib::Request& req) -> std::shared_ptr<User> {
            auto it = sessions.find(BearerToken(req));
            return it == sessions.end() ? nullptr : users.GetUser(it->second);
        };

        server.Get("/api/health", [](const httplib::Request&, httplib::Response& res) {
            SendJson(res, 200, { { "ok", true } });
        });

        server.Post("/api/auth/register", [&](const httplib::Request& req, httplib::Response& res) {
            json body;
            if (!ParseBody(req, res, body)) return;

            const std::string username = GetString(body, "username");
            const std::string email = GetString(body, "email");
            const std::string password = GetString(body, "password");
            if (username.empty() || email.empty() || password.empty())
            {
                SendError(res, 400, "Username, email and password are required.");
                return;
            }

            std::shared_ptr<User> user;
            try
            {
                user = users.CreateUser(username, email, password);
            }
            catch (const DatabaseError&)
            {
                SendError(res, 409, "That username or email is already taken.");
                return;
            }
            SendJson(res, 201, createSession(*user));
        });

        server.Post("/api/auth/login", [&](const httplib::Request& req, httplib::Response& res) {
            json body;
            if (!ParseBody(req, res, body)) return;

            const std::string username = GetString(body, "username");
            const std::string password = GetString(body, "password");

            auto user = users.FindByUsername(username);
            // Same message for unknown user and wrong password, so usernames can't be probed.
            if (!user || !PasswordHasher::Verify(password, user->GetPassword()))
            {
                SendError(res, 401, "Invalid username or password.");
                return;
            }

            user->SetLastLoginAt(std::chrono::system_clock::now());
            users.UpdateUser(*user);
            SendJson(res, 200, createSession(*user));
        });

        server.Get("/api/auth/me", [&](const httplib::Request& req, httplib::Response& res) {
            auto user = currentUser(req);
            if (!user)
            {
                SendError(res, 401, "Not logged in.");
                return;
            }
            SendJson(res, 200, ToJson(*user));
        });

        server.Post("/api/auth/logout", [&](const httplib::Request& req, httplib::Response& res) {
            sessions.erase(BearerToken(req));
            res.status = 204;
        });

        // Projects the logged-in user is a member of (owners included).
        server.Get("/api/projects", [&](const httplib::Request& req, httplib::Response& res) {
            auto user = currentUser(req);
            if (!user)
            {
                SendError(res, 401, "Not logged in.");
                return;
            }

            json list = json::array();
            for (const auto& project : projects.ListForUser(user->GetId()))
            {
                list.push_back(ToJson(*project));
            }
            SendJson(res, 200, list);
        });

        // Body: { "name": string, "description"?: string }. The logged-in user becomes the owner.
        server.Post("/api/projects", [&](const httplib::Request& req, httplib::Response& res) {
            auto user = currentUser(req);
            if (!user)
            {
                SendError(res, 401, "Not logged in.");
                return;
            }

            json body;
            if (!ParseBody(req, res, body)) return;

            const std::string name = GetString(body, "name");
            const std::string description = GetString(body, "description");
            if (name.empty())
            {
                SendError(res, 400, "Project name is required.");
                return;
            }

            std::shared_ptr<Project> project;
            try
            {
                project = projects.CreateProject(name, description, user->GetId());
            }
            catch (const DatabaseError&)
            {
                SendError(res, 409, "A project with that name already exists.");
                return;
            }
            SendJson(res, 201, ToJson(*project));
        });

        // For /api/projects/<id>/... routes: checks login, that the project exists and that the
        // user is a member. On failure sends 400/401/403/404 and returns nullptr.
        auto requireProjectMember = [&](const httplib::Request& req, httplib::Response& res, int& projectId) -> std::shared_ptr<User> {
            auto user = currentUser(req);
            if (!user)
            {
                SendError(res, 401, "Not logged in.");
                return nullptr;
            }
            try
            {
                projectId = std::stoi(req.matches[1].str());
            }
            catch (const std::exception&) // invalid_argument / out_of_range
            {
                SendError(res, 400, "Invalid project id.");
                return nullptr;
            }
            auto project = projects.GetProject(projectId);
            if (!project)
            {
                SendError(res, 404, "Project not found.");
                return nullptr;
            }
            if (!project->hasMember(user->GetId()))
            {
                SendError(res, 403, "You are not a member of this project.");
                return nullptr;
            }
            return user;
        };

        // Body: { "name": string, "description"?: string }. Any member can edit the project.
        server.Put(R"(/api/projects/(\d+))", [&](const httplib::Request& req, httplib::Response& res) {
            int projectId = 0;
            auto user = requireProjectMember(req, res, projectId);
            if (!user) return;

            json body;
            if (!ParseBody(req, res, body)) return;

            const std::string name = Trim(GetString(body, "name"));
            const std::string description = Trim(GetString(body, "description"));
            if (name.empty())
            {
                SendError(res, 400, "Project name is required.");
                return;
            }
            if (name.size() > MaxColumnTitleLength) // same 100-character limit as the UI
            {
                SendError(res, 400, "Project name must be at most 100 characters.");
                return;
            }

            try
            {
                auto project = projects.UpdateProject(projectId, name, description, user->GetId());
                if (!project)
                {
                    SendError(res, 404, "Project not found.");
                    return;
                }
                SendJson(res, 200, ToJson(*project));
            }
            catch (const DatabaseError&)
            {
                SendError(res, 409, "A project with that name already exists.");
            }
        });

        // Owner only. The project's tasks, columns and memberships go with it (ON DELETE CASCADE).
        server.Delete(R"(/api/projects/(\d+))", [&](const httplib::Request& req, httplib::Response& res) {
            int projectId = 0;
            auto user = requireProjectMember(req, res, projectId);
            if (!user) return;

            if (!projects.RemoveProject(projectId, user->GetId()))
            {
                SendError(res, 403, "Only the project owner can delete it.");
                return;
            }
            res.status = 204;
        });

        // Board columns of one project, left to right.
        server.Get(R"(/api/projects/(\d+)/columns)", [&](const httplib::Request& req, httplib::Response& res) {
            int projectId = 0;
            if (!requireProjectMember(req, res, projectId)) return;

            json list = json::array();
            for (const auto& column : tasks.ListColumns(projectId))
            {
                list.push_back(ToJson(column));
            }
            SendJson(res, 200, list);
        });

        // Body: { "title": string }. The new column goes at the right end of the board.
        server.Post(R"(/api/projects/(\d+)/columns)", [&](const httplib::Request& req, httplib::Response& res) {
            int projectId = 0;
            if (!requireProjectMember(req, res, projectId)) return;

            json body;
            if (!ParseBody(req, res, body)) return;

            const std::string title = Trim(GetString(body, "title"));
            if (title.empty())
            {
                SendError(res, 400, "Column title is required.");
                return;
            }
            if (title.size() > MaxColumnTitleLength)
            {
                SendError(res, 400, "Column title must be at most 100 characters.");
                return;
            }

            try
            {
                SendJson(res, 201, ToJson(tasks.CreateColumn(projectId, title)));
            }
            catch (const DatabaseError& e)
            {
                std::cerr << "Create column failed: " << e.what() << "\n";
                SendError(res, 500, "Could not save the column.");
            }
        });

        // Body: { "title": string }. Renames the column; its tasks stay in it.
        server.Patch(R"(/api/projects/(\d+)/columns/(\d+))", [&](const httplib::Request& req, httplib::Response& res) {
            int projectId = 0;
            if (!requireProjectMember(req, res, projectId)) return;

            int key = 0;
            try
            {
                key = std::stoi(req.matches[2].str());
            }
            catch (const std::exception&)
            {
                SendError(res, 400, "Invalid column id.");
                return;
            }

            json body;
            if (!ParseBody(req, res, body)) return;

            const std::string title = Trim(GetString(body, "title"));
            if (title.empty())
            {
                SendError(res, 400, "Column title is required.");
                return;
            }
            if (title.size() > MaxColumnTitleLength)
            {
                SendError(res, 400, "Column title must be at most 100 characters.");
                return;
            }

            try
            {
                if (!tasks.RenameColumn(projectId, key, title))
                {
                    SendError(res, 404, "Column not found.");
                    return;
                }
            }
            catch (const DatabaseError& e)
            {
                std::cerr << "Rename column failed: " << e.what() << "\n";
                SendError(res, 500, "Could not save the column.");
                return;
            }
            SendJson(res, 200, ToJson(BoardColumn{ key, title }));
        });

        // Tasks of one project, ordered by id.
        server.Get(R"(/api/projects/(\d+)/tasks)", [&](const httplib::Request& req, httplib::Response& res) {
            int projectId = 0;
            if (!requireProjectMember(req, res, projectId)) return;

            json list = json::array();
            for (const auto& task : tasks.GetTasksByProjectId(projectId))
            {
                list.push_back(ToJson(task));
            }
            SendJson(res, 200, list);
        });

        // Body: { "title": string, "description"?: string, "status"?: 0-3, "priority"?: 0-3 }.
        // The logged-in user becomes the creator.
        server.Post(R"(/api/projects/(\d+)/tasks)", [&](const httplib::Request& req, httplib::Response& res) {
            int projectId = 0;
            auto user = requireProjectMember(req, res, projectId);
            if (!user) return;

            json body;
            if (!ParseBody(req, res, body)) return;

            const std::string title = Trim(GetString(body, "title"));
            if (title.empty())
            {
                SendError(res, 400, "Task title is required.");
                return;
            }
            if (title.size() > MaxTaskTitleLength)
            {
                SendError(res, 400, "Task title must be at most 200 characters.");
                return;
            }
            const std::string description = GetString(body, "description");

            int status = 0;
            int priority = 0;
            // status is the key of one of this project's columns (To Do by default).
            if (!GetEnumField(body, "status", INT_MAX, static_cast<int>(TaskStatus::Todo), status))
            {
                SendError(res, 400, "Task status must be a column number.");
                return;
            }
            bool columnExists = false;
            for (const auto& column : tasks.ListColumns(projectId))
            {
                if (column.key == status) columnExists = true;
            }
            if (!columnExists)
            {
                SendError(res, 400, "That column does not exist in this project.");
                return;
            }
            if (!GetEnumField(body, "priority", static_cast<int>(TaskPriority::Critical), static_cast<int>(TaskPriority::Medium), priority))
            {
                SendError(res, 400, "Task priority must be an integer from 0 to 3.");
                return;
            }

            std::shared_ptr<Task> task;
            try
            {
                task = tasks.CreateTask(projectId, title, description, user->GetId(), std::nullopt,
                    static_cast<TaskStatus>(status), static_cast<TaskPriority>(priority));
            }
            catch (const DatabaseError& e)
            {
                std::cerr << "Create task failed: " << e.what() << "\n";
                SendError(res, 500, "Could not save the task.");
                return;
            }
            SendJson(res, 201, ToJson(*task));
        });

        // Loads the task named in the URL and checks it belongs to the project in the URL, so a
        // member of one project can't touch another project's tasks. Sends 404 and returns null if not.
        auto findProjectTask = [&](const httplib::Request& req, httplib::Response& res, int projectId) -> std::shared_ptr<Task> {
            int taskId = 0;
            try
            {
                taskId = std::stoi(req.matches[2].str());
            }
            catch (const std::exception&)
            {
                SendError(res, 400, "Invalid task id.");
                return nullptr;
            }
            auto task = tasks.GetTask(taskId);
            if (!task || task->GetProjectId() != projectId)
            {
                SendError(res, 404, "Task not found.");
                return nullptr;
            }
            return task;
        };

        // Body: any of { "title", "description", "status", "priority" }; omitted fields are kept.
        server.Patch(R"(/api/projects/(\d+)/tasks/(\d+))", [&](const httplib::Request& req, httplib::Response& res) {
            int projectId = 0;
            if (!requireProjectMember(req, res, projectId)) return;
            auto existing = findProjectTask(req, res, projectId);
            if (!existing) return;

            json body;
            if (!ParseBody(req, res, body)) return;

            std::string title = existing->GetTitle();
            if (body.contains("title"))
            {
                title = Trim(GetString(body, "title"));
                if (title.empty())
                {
                    SendError(res, 400, "Task title is required.");
                    return;
                }
                if (title.size() > MaxTaskTitleLength)
                {
                    SendError(res, 400, "Task title must be at most 200 characters.");
                    return;
                }
            }
            const std::string description = body.contains("description") ? GetString(body, "description") : existing->GetDescription();

            int status = static_cast<int>(existing->GetStatus());
            if (!GetEnumField(body, "status", INT_MAX, status, status))
            {
                SendError(res, 400, "Task status must be a column number.");
                return;
            }
            bool columnExists = false;
            for (const auto& column : tasks.ListColumns(projectId))
            {
                if (column.key == status) columnExists = true;
            }
            if (!columnExists)
            {
                SendError(res, 400, "That column does not exist in this project.");
                return;
            }
            int priority = static_cast<int>(existing->GetPriority());
            if (!GetEnumField(body, "priority", static_cast<int>(TaskPriority::Critical), priority, priority))
            {
                SendError(res, 400, "Task priority must be an integer from 0 to 3.");
                return;
            }

            Task updated(existing->GetId(), projectId, title, description, existing->GetCreatorId(),
                existing->GetAssigneeId(), static_cast<TaskStatus>(status), static_cast<TaskPriority>(priority));
            try
            {
                tasks.UpdateTask(updated);
            }
            catch (const DatabaseError& e)
            {
                std::cerr << "Update task failed: " << e.what() << "\n";
                SendError(res, 500, "Could not save the task.");
                return;
            }
            SendJson(res, 200, ToJson(updated));
        });

        // Any project member can delete a task.
        server.Delete(R"(/api/projects/(\d+)/tasks/(\d+))", [&](const httplib::Request& req, httplib::Response& res) {
            int projectId = 0;
            if (!requireProjectMember(req, res, projectId)) return;
            auto existing = findProjectTask(req, res, projectId);
            if (!existing) return;

            try
            {
                tasks.RemoveTask(existing->GetId());
            }
            catch (const DatabaseError& e)
            {
                std::cerr << "Delete task failed: " << e.what() << "\n";
                SendError(res, 500, "Could not delete the task.");
                return;
            }
            res.status = 204;
        });

        // Turn uncaught exceptions (e.g. a DatabaseError) into a 500 instead of killing the thread.
        server.set_exception_handler([](const httplib::Request&, httplib::Response& res, std::exception_ptr ep) {
            try
            {
                std::rethrow_exception(ep);
            }
            catch (const std::exception& e)
            {
                std::cerr << "HTTP API error: " << e.what() << "\n";
            }
            catch (...)
            {
            }
            SendError(res, 500, "Internal server error.");
        });

        std::cout << "HTTP API listening on http://localhost:" << port << "\n";
        if (!server.listen("127.0.0.1", port))
        {
            std::cerr << "HTTP API failed to listen on port " << port << "\n";
        }
    }
    catch (const DatabaseError& e)
    {
        std::cerr << "HTTP API database error: " << e.what() << "\n";
    }
}
