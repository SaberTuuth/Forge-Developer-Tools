#include "HttpApi.h"

#include <chrono>
#include <iostream>
#include <memory>
#include <string>
#include <unordered_map>

#include <httplib.h>
#include <nlohmann/json.hpp>

#include "database.h"
#include "passwordhasher.h"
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
