# Dear ImGui, a git submodule. Draws the control panel.
set(IMGUI ${PROJECT_SOURCE_DIR}/third_party/imgui)
if(NOT EXISTS ${IMGUI}/imgui.cpp)
  message(FATAL_ERROR "Dear ImGui is missing. Run: git submodule update --init")
endif()
add_library(imgui STATIC
  ${IMGUI}/imgui.cpp
  ${IMGUI}/imgui_draw.cpp
  ${IMGUI}/imgui_tables.cpp
  ${IMGUI}/imgui_widgets.cpp
  ${IMGUI}/misc/cpp/imgui_stdlib.cpp
  ${IMGUI}/backends/imgui_impl_glfw.cpp
  ${IMGUI}/backends/imgui_impl_opengl3.cpp
)
target_compile_features(imgui PUBLIC cxx_std_20)
target_include_directories(imgui SYSTEM PUBLIC ${IMGUI} ${IMGUI}/backends ${IMGUI}/misc/cpp)
target_link_libraries(imgui PUBLIC glfw ${CMAKE_DL_LIBS})

# What the apps have in common: the menu's looks, and window and mouse handling.
add_library(shared STATIC comfort.cpp controls.cpp draw_timer.cpp frame_clock.cpp full_view.cpp menu.cpp program.cpp tube_screen.cpp widgets.cpp)
target_compile_options(shared PRIVATE -Wall -Wextra)
target_compile_definitions(shared PRIVATE MENU_FONT="${IMGUI}/misc/fonts/Karla-Regular.ttf" SCREEN_FONT="${IMGUI}/misc/fonts/Cousine-Regular.ttf")
target_include_directories(shared PUBLIC ${PROJECT_SOURCE_DIR}/apps)
target_link_libraries(shared PUBLIC engine::core imgui)
