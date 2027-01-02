# Each folder is a library of its own, and may only use the ones it links to:
#
#   music     the synthesizer; knows nothing about graphics
#   core      spaces, cameras, walking, shaders, screenshots and recording
#   objects   sand, trees, mold and hands, all made by the program itself
#   rendering puts it all on the screen
#
# Most programs just link to engine::engine, which is all of them.

function(add_engine_part name)
  add_library(engine_${name} STATIC ${ARGN})
  add_library(engine::${name} ALIAS engine_${name})
  target_compile_features(engine_${name} PUBLIC cxx_std_20)
  target_compile_options(engine_${name} PRIVATE -Wall -Wextra)
  target_include_directories(engine_${name} PUBLIC ${PROJECT_SOURCE_DIR})
endfunction()

add_engine_part(music
  music/break_beat.cpp
  music/broken_machine.cpp
  music/camera_sound.cpp
  music/footsteps.cpp
  music/keyboard.cpp
  music/lab_room.cpp
  music/music.cpp
  music/music_synth.cpp
  music/snap_echo.cpp
  music/group_snap.cpp
)
target_link_libraries(engine_music PUBLIC Threads::Threads PRIVATE ${CMAKE_DL_LIBS})

add_engine_part(core
  core/camera.cpp
  core/child_program.cpp
  core/door_place.cpp
  core/floor.cpp
  core/geometry.cpp
  core/look.cpp
  core/mesh.cpp
  core/painting.cpp
  core/ray_nodes.cpp
  core/recorder.cpp
  core/draw_target.cpp
  core/screenshot.cpp
  core/shader.cpp
  core/shape_mesh.cpp
  core/side_work.cpp
  core/uniforms.cpp
  core/video_player.cpp
  core/view.cpp
  core/walker.cpp
  core/whirlpool.cpp
)
# Shaders are loaded from the source tree, so editing one needs no rebuild.
target_compile_definitions(engine_core PRIVATE ENGINE_SHADER_FOLDER="${CMAKE_CURRENT_SOURCE_DIR}/shaders")
target_link_libraries(engine_core PUBLIC glfw OpenGL::GL glm::glm Threads::Threads)

add_engine_part(objects
  objects/arm.cpp
  objects/chart.cpp
  objects/curtain.cpp
  objects/ground.cpp
  objects/ground_textures.cpp
  objects/hand_mesh.cpp
  objects/hand_things.cpp
  objects/hands.cpp
  objects/lab.cpp
  objects/leaf.cpp
  objects/line_mesh.cpp
  objects/line_painter.cpp
  objects/lsystem.cpp
  objects/mold.cpp
  objects/mold_desk.cpp
  objects/mold_hands.cpp
  objects/mold_mesh.cpp
  objects/mold_painter.cpp
  objects/moon.cpp
  objects/moon_land.cpp
  objects/mountain.cpp
  objects/mountain_land.cpp
  objects/nature.cpp
  objects/packed_nodes.cpp
  objects/physarum.cpp
  objects/rocks.cpp
  objects/sand_texture.cpp
  objects/sun_map.cpp
  objects/terminal.cpp
  objects/tree_model.cpp
)
target_link_libraries(engine_objects PUBLIC engine_core)

add_engine_part(rendering
  rendering/cinema.cpp
  rendering/cloud_breaks.cpp
  rendering/corridor.cpp
  rendering/film.cpp
  rendering/physarum_lab.cpp
  rendering/mold_film.cpp
  rendering/raster_lab.cpp
  rendering/raster_moon.cpp
  rendering/raster_mountain.cpp
  rendering/raster_renderer.cpp
  rendering/ray_renderer.cpp
  rendering/renderer.cpp
)
target_link_libraries(engine_rendering PUBLIC engine_objects)

add_library(engine_all INTERFACE)
add_library(engine::engine ALIAS engine_all)
target_link_libraries(engine_all INTERFACE engine_rendering engine_music)
