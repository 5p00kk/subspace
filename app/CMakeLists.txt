add_executable(app main.cpp panel.cpp scene.cpp)
target_compile_options(app PRIVATE -Wall -Wextra)
target_compile_definitions(app PRIVATE
  PROJECT_FOLDER="${PROJECT_SOURCE_DIR}"
)
target_link_libraries(app PRIVATE engine::engine shared)
