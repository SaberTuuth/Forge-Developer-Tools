add_library(Core STATIC)

target_sources(Core
    PRIVATE
        src/Config.cpp
        src/user.cpp
        src/authentication.cpp
        src/usermanager.cpp
        src/userrepository.cpp
        src/passwordhasher.cpp
)

target_include_directories(Core
    PUBLIC
        include
)

target_link_libraries(Core
	PUBLIC
        Database
    PRIVATE
        bcrypt
)