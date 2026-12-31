add_executable(plants main.cpp design.cpp gardener.cpp panel.cpp plants.cpp screen.cpp)
target_compile_options(plants PRIVATE -Wall -Wextra)
target_link_libraries(plants PRIVATE engine::engine shared)
