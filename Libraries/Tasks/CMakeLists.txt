add_library(Tasks STATIC)

target_sources(Tasks
	PRIVATE
		src/task.cpp
		src/taskmanager.cpp
		src/taskrepository.cpp
)

target_include_directories(Tasks
	PUBLIC
		include
)

target_link_libraries(Tasks
	PUBLIC
		Database
)
