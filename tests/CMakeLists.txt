add_executable(DatabaseTests DatabaseTests.cpp)

target_link_libraries(DatabaseTests
	PRIVATE
		Database
)

add_test(NAME DatabaseTests COMMAND DatabaseTests)

add_executable(RepositoryTests RepositoryTests.cpp)

target_link_libraries(RepositoryTests
	PRIVATE
		Core
		Project
		Tasks
		Database
)

add_test(NAME RepositoryTests COMMAND RepositoryTests)
