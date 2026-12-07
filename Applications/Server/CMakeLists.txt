add_executable(Server
    main.cpp
    HttpApi.cpp
)

target_link_libraries(Server
    Networking
    Core
    Database
    Project
    Tasks
    httplib
    nlohmann_json::nlohmann_json
)

# cpp-httplib needs the Windows 10 API level; NOMINMAX stops windows.h's min/max macros
# from breaking std::min/std::max (used by nlohmann/json).
target_compile_definitions(Server
    PRIVATE
        _WIN32_WINNT=0x0A00
        NOMINMAX
)
