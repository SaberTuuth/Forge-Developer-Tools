#pragma once

#include <string>

class Config
{

public:

	Config() = default;

    std::string ServerIP = "127.0.0.1";

    uint16_t Port = 8080;         // TCP protocol (console Client)

    uint16_t HttpPort = 8081;     // HTTP JSON API (React web app)

    uint32_t WorkerTimeout = 10;

    uint32_t MaxWorkers = 8;
};

