#include "HttpApi.h"

#include <chrono>
#include <algorithm>
#include <climits>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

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

    // For responses about the logged-in user only: member lists use ToJson so emails stay private.
    json ToOwnJson(const User& user)
    {
        json result = ToJson(user);
        result["email"] = user.GetEmail();
        return result;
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
            { "dueDate", task.GetDueDate() ? json(*task.GetDueDate()) : json(nullptr) },
        };
    }

    // Shapes must match `ChecklistItem` and `Attachment` in Applications/Web/src/types.ts.
    json ToJson(const ChecklistItem& item)
    {
        return { { "id", item.id }, { "taskId", item.taskId }, { "text", item.text }, { "done", item.done } };
    }

    json ToJson(const Attachment& a)
    {
        return { { "id", a.id }, { "taskId", a.taskId }, { "filename", a.filename }, { "mimeType", a.mimeType }, { "size", a.size } };
    }

    std::string Trim(const std::string& text); // defined below

    // Accepts "YYYY-MM-DD" with a plausible month and day.
    bool IsValidDate(const std::string& text)
    {
        if (text.size() != 10 || text[4] != '-' || text[7] != '-') return false;
        for (size_t i = 0; i < text.size(); ++i)
        {
            if (i != 4 && i != 7 && (text[i] < '0' || text[i] > '9')) return false;
        }
        const int month = std::stoi(text.substr(5, 2));
        const int day = std::stoi(text.substr(8, 2));
        return month >= 1 && month <= 12 && day >= 1 && day <= 31;
    }

    // Keeps just the file name (no directories), drops control characters, caps the length.
    std::string SanitizeFilename(const std::string& raw)
    {
        std::string name = raw.substr(raw.find_last_of("/\\") == std::string::npos ? 0 : raw.find_last_of("/\\") + 1);
        std::string clean;
        for (unsigned char c : name)
        {
            if (c >= 32 && c != 127) clean.push_back(static_cast<char>(c));
        }
        clean = Trim(clean);
        if (clean.size() > 255) clean.resize(255);
        return clean.empty() ? "file" : clean;
    }

    constexpr size_t MaxAttachmentBytes = 10 * 1024 * 1024;

    // Shape must match `BoardColumn` in Applications/Web/src/types.ts.
    json ToJson(const BoardColumn& column)
    {
        return { { "key", column.key }, { "title", column.title } };
    }

    constexpr size_t MaxTaskTitleLength = 200;
    constexpr size_t MaxDisplayNameLength = 100;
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
        server.set_payload_max_length(MaxAttachmentBytes + 1024 * 1024); // uploads are sent as the raw request body

        // Uploaded files live next to the database, one file per attachment named by its id.
        const std::filesystem::path attachmentDir = std::filesystem::path(dbPath).parent_path() / "attachments";
        std::filesystem::create_directories(attachmentDir);
        auto attachmentPath = [&](int id) { return attachmentDir / std::to_string(id); };

        // One worker thread: the Database connection, UserManager cache and sessions map
        // above are only ever touched from that thread, so no locking is needed.
        server.new_task_queue = [] { return new httplib::ThreadPool(1); };

        auto createSession = [&](const User& user) {
            std::string token = GenerateSecureToken();
            sessions[token] = user.GetId();
            return json{ { "token", token }, { "user", ToOwnJson(user) } };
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
            SendJson(res, 200, ToOwnJson(*user));
        });

        // Updates the logged-in user's own profile. The user comes from the token, never the request.
        server.Patch("/api/auth/me", [&](const httplib::Request& req, httplib::Response& res) {
            auto user = currentUser(req);
            if (!user)
            {
                SendError(res, 401, "Not logged in.");
                return;
            }
            json body;
            if (!ParseBody(req, res, body)) return;

            const std::string displayName = Trim(GetString(body, "displayName"));
            if (displayName.empty() || displayName.size() > MaxDisplayNameLength)
            {
                SendError(res, 400, "Display name must be 1 to 100 characters.");
                return;
            }

            User updated = *user;
            updated.SetDisplayName(displayName);
            users.UpdateUser(updated);
            SendJson(res, 200, ToOwnJson(updated));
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

        // ---- Members ----

        // Everyone on the project (owner included), ordered by id.
        server.Get(R"(/api/projects/(\d+)/members)", [&](const httplib::Request& req, httplib::Response& res) {
            int projectId = 0;
            if (!requireProjectMember(req, res, projectId)) return;

            const auto& memberIds = projects.GetProject(projectId)->getMemberIds();
            std::vector<int> ids(memberIds.begin(), memberIds.end());
            std::sort(ids.begin(), ids.end());
            json list = json::array();
            for (int id : ids)
            {
                if (auto member = users.GetUser(id)) list.push_back(ToJson(*member));
            }
            SendJson(res, 200, list);
        });

        // Body: { "username": string }. Owner only; returns the added user.
        server.Post(R"(/api/projects/(\d+)/members)", [&](const httplib::Request& req, httplib::Response& res) {
            int projectId = 0;
            auto user = requireProjectMember(req, res, projectId);
            if (!user) return;
            auto project = projects.GetProject(projectId);
            if (project->GetOwnerId() != user->GetId())
            {
                SendError(res, 403, "Only the project owner can add members.");
                return;
            }

            json body;
            if (!ParseBody(req, res, body)) return;
            const std::string username = Trim(GetString(body, "username"));
            if (username.empty())
            {
                SendError(res, 400, "Enter a username.");
                return;
            }
            auto newMember = users.FindByUsername(username);
            if (!newMember)
            {
                SendError(res, 404, "No user with that username.");
                return;
            }
            if (project->hasMember(newMember->GetId()))
            {
                SendError(res, 409, "That user is already a member.");
                return;
            }
            projects.AddMember(projectId, newMember->GetId(), user->GetId());
            SendJson(res, 201, ToJson(*newMember));
        });

        // The owner can remove anyone but themselves; any member can remove themselves (leave).
        // Tasks assigned to the removed member become unassigned.
        server.Delete(R"(/api/projects/(\d+)/members/(\d+))", [&](const httplib::Request& req, httplib::Response& res) {
            int projectId = 0;
            auto user = requireProjectMember(req, res, projectId);
            if (!user) return;

            int targetId = 0;
            try { targetId = std::stoi(req.matches[2].str()); }
            catch (const std::exception&) { SendError(res, 400, "Invalid user id."); return; }

            auto project = projects.GetProject(projectId);
            if (targetId == project->GetOwnerId())
            {
                SendError(res, 400, "The project owner can't be removed.");
                return;
            }
            if (!project->hasMember(targetId))
            {
                SendError(res, 404, "That user is not a member of this project.");
                return;
            }
            if (user->GetId() != project->GetOwnerId() && user->GetId() != targetId)
            {
                SendError(res, 403, "Only the project owner can remove other members.");
                return;
            }
            projects.RemoveMember(projectId, targetId, user->GetId());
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

        // Deletes a column together with the tasks in it. A board always keeps at least one column.
        server.Delete(R"(/api/projects/(\d+)/columns/(\d+))", [&](const httplib::Request& req, httplib::Response& res) {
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

            try
            {
                if (tasks.ListColumns(projectId).size() <= 1)
                {
                    SendError(res, 400, "A board needs at least one column.");
                    return;
                }
                if (!tasks.RemoveColumn(projectId, key))
                {
                    SendError(res, 404, "Column not found.");
                    return;
                }
            }
            catch (const DatabaseError& e)
            {
                std::cerr << "Delete column failed: " << e.what() << "\n";
                SendError(res, 500, "Could not delete the column.");
                return;
            }
            res.status = 204;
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

            // "dueDate": "YYYY-MM-DD" sets it, null clears it, omitted keeps it.
            std::optional<std::string> dueDate = existing->GetDueDate();
            if (body.contains("dueDate"))
            {
                const auto& value = body["dueDate"];
                if (value.is_null())
                {
                    dueDate = std::nullopt;
                }
                else if (value.is_string() && IsValidDate(value.get<std::string>()))
                {
                    dueDate = value.get<std::string>();
                }
                else
                {
                    SendError(res, 400, "Due date must be a date like 2026-12-31, or null.");
                    return;
                }
            }

            // "assigneeId": a project member's id sets it, null clears it, omitted keeps it.
            std::optional<int> assignee = existing->GetAssigneeId();
            if (body.contains("assigneeId"))
            {
                const auto& value = body["assigneeId"];
                if (value.is_null())
                {
                    assignee = std::nullopt;
                }
                else if (value.is_number_integer() && projects.GetProject(projectId)->hasMember(value.get<int>()))
                {
                    assignee = value.get<int>();
                }
                else
                {
                    SendError(res, 400, "Assignee must be a member of this project, or null.");
                    return;
                }
            }

            Task updated(existing->GetId(), projectId, title, description, existing->GetCreatorId(),
                assignee, static_cast<TaskStatus>(status), static_cast<TaskPriority>(priority), dueDate);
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
                for (const auto& attachment : tasks.ListAttachments(existing->GetId()))
                {
                    std::error_code ignored;
                    std::filesystem::remove(attachmentPath(attachment.id), ignored);
                }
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

        // ---- Checklist ----

        server.Get(R"(/api/projects/(\d+)/tasks/(\d+)/checklist)", [&](const httplib::Request& req, httplib::Response& res) {
            int projectId = 0;
            if (!requireProjectMember(req, res, projectId)) return;
            auto task = findProjectTask(req, res, projectId);
            if (!task) return;

            json list = json::array();
            for (const auto& item : tasks.ListChecklist(task->GetId())) list.push_back(ToJson(item));
            SendJson(res, 200, list);
        });

        // Body: { "text": string }
        server.Post(R"(/api/projects/(\d+)/tasks/(\d+)/checklist)", [&](const httplib::Request& req, httplib::Response& res) {
            int projectId = 0;
            if (!requireProjectMember(req, res, projectId)) return;
            auto task = findProjectTask(req, res, projectId);
            if (!task) return;

            json body;
            if (!ParseBody(req, res, body)) return;
            const std::string text = Trim(GetString(body, "text"));
            if (text.empty())
            {
                SendError(res, 400, "Checklist item text is required.");
                return;
            }
            if (text.size() > MaxTaskTitleLength)
            {
                SendError(res, 400, "Checklist item must be at most 200 characters.");
                return;
            }
            SendJson(res, 201, ToJson(tasks.AddChecklistItem(task->GetId(), text)));
        });

        // Body: { "text"?: string, "done"?: boolean }; omitted fields are kept.
        server.Patch(R"(/api/projects/(\d+)/tasks/(\d+)/checklist/(\d+))", [&](const httplib::Request& req, httplib::Response& res) {
            int projectId = 0;
            if (!requireProjectMember(req, res, projectId)) return;
            auto task = findProjectTask(req, res, projectId);
            if (!task) return;

            json body;
            if (!ParseBody(req, res, body)) return;

            int itemId = 0;
            try { itemId = std::stoi(req.matches[3].str()); }
            catch (const std::exception&) { SendError(res, 400, "Invalid item id."); return; }

            std::optional<ChecklistItem> current;
            for (const auto& item : tasks.ListChecklist(task->GetId()))
            {
                if (item.id == itemId) current = item;
            }
            if (!current)
            {
                SendError(res, 404, "Checklist item not found.");
                return;
            }

            std::string text = current->text;
            if (body.contains("text"))
            {
                text = Trim(GetString(body, "text"));
                if (text.empty() || text.size() > MaxTaskTitleLength)
                {
                    SendError(res, 400, "Checklist item text must be 1 to 200 characters.");
                    return;
                }
            }
            bool done = current->done;
            if (body.contains("done"))
            {
                if (!body["done"].is_boolean())
                {
                    SendError(res, 400, "\"done\" must be true or false.");
                    return;
                }
                done = body["done"].get<bool>();
            }
            tasks.UpdateChecklistItem(task->GetId(), itemId, text, done);
            SendJson(res, 200, ToJson(ChecklistItem{ itemId, task->GetId(), text, done }));
        });

        server.Delete(R"(/api/projects/(\d+)/tasks/(\d+)/checklist/(\d+))", [&](const httplib::Request& req, httplib::Response& res) {
            int projectId = 0;
            if (!requireProjectMember(req, res, projectId)) return;
            auto task = findProjectTask(req, res, projectId);
            if (!task) return;

            int itemId = 0;
            try { itemId = std::stoi(req.matches[3].str()); }
            catch (const std::exception&) { SendError(res, 400, "Invalid item id."); return; }

            if (!tasks.RemoveChecklistItem(task->GetId(), itemId))
            {
                SendError(res, 404, "Checklist item not found.");
                return;
            }
            res.status = 204;
        });

        // ---- Attachments ----

        server.Get(R"(/api/projects/(\d+)/tasks/(\d+)/attachments)", [&](const httplib::Request& req, httplib::Response& res) {
            int projectId = 0;
            if (!requireProjectMember(req, res, projectId)) return;
            auto task = findProjectTask(req, res, projectId);
            if (!task) return;

            json list = json::array();
            for (const auto& a : tasks.ListAttachments(task->GetId())) list.push_back(ToJson(a));
            SendJson(res, 200, list);
        });

        // The request body is the raw file; the name goes in the query string (?name=photo.png)
        // and the type in Content-Type. Limited to 10 MB.
        server.Post(R"(/api/projects/(\d+)/tasks/(\d+)/attachments)", [&](const httplib::Request& req, httplib::Response& res) {
            int projectId = 0;
            if (!requireProjectMember(req, res, projectId)) return;
            auto task = findProjectTask(req, res, projectId);
            if (!task) return;

            if (req.body.empty())
            {
                SendError(res, 400, "The file is empty.");
                return;
            }
            if (req.body.size() > MaxAttachmentBytes)
            {
                SendError(res, 400, "Files must be 10 MB or smaller.");
                return;
            }

            const std::string filename = SanitizeFilename(req.get_param_value("name"));
            std::string mimeType = req.get_header_value("Content-Type");
            if (mimeType.empty()) mimeType = "application/octet-stream";

            try
            {
                const Attachment attachment = tasks.AddAttachment(task->GetId(), filename, mimeType, static_cast<long long>(req.body.size()));
                std::ofstream file(attachmentPath(attachment.id), std::ios::binary);
                file.write(req.body.data(), static_cast<std::streamsize>(req.body.size()));
                file.close();
                if (!file)
                {
                    tasks.RemoveAttachment(task->GetId(), attachment.id);
                    SendError(res, 500, "Could not store the file.");
                    return;
                }
                SendJson(res, 201, ToJson(attachment));
            }
            catch (const DatabaseError& e)
            {
                std::cerr << "Add attachment failed: " << e.what() << "\n";
                SendError(res, 500, "Could not save the attachment.");
            }
        });

        // Sends the file back. The web app fetches it with its token and shows it via a blob URL.
        server.Get(R"(/api/projects/(\d+)/tasks/(\d+)/attachments/(\d+))", [&](const httplib::Request& req, httplib::Response& res) {
            int projectId = 0;
            if (!requireProjectMember(req, res, projectId)) return;
            auto task = findProjectTask(req, res, projectId);
            if (!task) return;

            int attachmentId = 0;
            try { attachmentId = std::stoi(req.matches[3].str()); }
            catch (const std::exception&) { SendError(res, 400, "Invalid attachment id."); return; }

            auto attachment = tasks.GetAttachment(task->GetId(), attachmentId);
            std::ifstream file;
            if (attachment) file.open(attachmentPath(attachment->id), std::ios::binary);
            if (!attachment || !file)
            {
                SendError(res, 404, "Attachment not found.");
                return;
            }
            std::string bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
            res.status = 200;
            res.set_header("X-Content-Type-Options", "nosniff");
            res.set_content(bytes, attachment->mimeType);
        });

        server.Delete(R"(/api/projects/(\d+)/tasks/(\d+)/attachments/(\d+))", [&](const httplib::Request& req, httplib::Response& res) {
            int projectId = 0;
            if (!requireProjectMember(req, res, projectId)) return;
            auto task = findProjectTask(req, res, projectId);
            if (!task) return;

            int attachmentId = 0;
            try { attachmentId = std::stoi(req.matches[3].str()); }
            catch (const std::exception&) { SendError(res, 400, "Invalid attachment id."); return; }

            if (!tasks.RemoveAttachment(task->GetId(), attachmentId))
            {
                SendError(res, 404, "Attachment not found.");
                return;
            }
            std::error_code ignored;
            std::filesystem::remove(attachmentPath(attachmentId), ignored);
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
