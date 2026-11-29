#pragma once

#include <cstdint>
#include <string>

// Runs the JSON HTTP API used by the React web app (Applications/Web) until the process exits.
// Blocks the calling thread, so start it on its own std::thread.
// Opens its own connection to the database at dbPath; it never shares the TcpServer's connection.
void RunHttpApi(const std::string& dbPath, uint16_t port);
