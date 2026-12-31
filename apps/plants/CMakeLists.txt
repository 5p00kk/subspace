add_executable(plants main.cpp gardener.cpp panel.cpp plants.cpp)
target_compile_options(plants PRIVATE -Wall -Wextra)
target_link_libraries(plants PRIVATE engine::engine shared)
