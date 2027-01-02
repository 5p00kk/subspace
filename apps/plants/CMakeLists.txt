add_executable(plants
  app.cpp
  caption.cpp
  cinema_visit.cpp
  corridor_visit.cpp
  crossing.cpp
  design.cpp
  game.cpp
  gardener.cpp
  gesture.cpp
  lights.cpp
  main.cpp
  panel.cpp
  passage.cpp
  photos.cpp
  physarum_computer.cpp
  physarum_presets.cpp
  physarum_visit.cpp
  place_sound.cpp
  plants.cpp
  radio.cpp
  screen.cpp
  screen_lock.cpp
  shoot.cpp
  steps.cpp
  vanishing.cpp
)
target_compile_options(plants PRIVATE -Wall -Wextra)
target_compile_definitions(plants PRIVATE
  PROJECT_FOLDER="${PROJECT_SOURCE_DIR}"
)
target_link_libraries(plants PRIVATE engine::engine shared)
