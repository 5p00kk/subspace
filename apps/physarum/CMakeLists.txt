add_executable(physarum main.cpp computer.cpp)
target_compile_options(physarum PRIVATE -Wall -Wextra)
target_link_libraries(physarum PRIVATE engine::rendering shared)
