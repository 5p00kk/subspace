add_executable(plants main.cpp caption.cpp cinema_visit.cpp corridor_visit.cpp crossing.cpp passage.cpp design.cpp gardener.cpp panel.cpp photos.cpp physarum_computer.cpp physarum_presets.cpp physarum_visit.cpp plants.cpp radio.cpp screen.cpp screen_lock.cpp steps.cpp)
target_compile_options(plants PRIVATE -Wall -Wextra)
target_compile_definitions(plants PRIVATE
  PROJECT_FOLDER="${PROJECT_SOURCE_DIR}"
)
target_link_libraries(plants PRIVATE engine::engine shared)
