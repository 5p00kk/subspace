add_executable(hyperspace main.cpp panel.cpp scene.cpp)
target_compile_options(hyperspace PRIVATE -Wall -Wextra)
target_compile_definitions(hyperspace PRIVATE
  PROJECT_FOLDER="${PROJECT_SOURCE_DIR}"
)
target_link_libraries(hyperspace PRIVATE engine::engine shared)
