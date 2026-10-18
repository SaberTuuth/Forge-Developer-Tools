add_library(Project STATIC)

target_sources(Project
   PRIVATE
     src/project.cpp
     src/ProjectManager.cpp
     src/Projectrepository.cpp
)

target_include_directories(Project
PUBLIC
    include
)

target_link_libraries(Project
	PUBLIC
        Database
)