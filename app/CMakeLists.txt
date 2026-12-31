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
  ${IMGUI}/backends/imgui_impl_glfw.cpp
  ${IMGUI}/backends/imgui_impl_opengl3.cpp
)
target_compile_features(imgui PUBLIC cxx_std_20)
target_include_directories(imgui SYSTEM PUBLIC ${IMGUI} ${IMGUI}/backends)
target_link_libraries(imgui PUBLIC glfw ${CMAKE_DL_LIBS})

add_executable(app draw_timer.cpp main.cpp panel.cpp scene.cpp widgets.cpp)
target_compile_options(app PRIVATE -Wall -Wextra)
target_compile_definitions(app PRIVATE
  PROJECT_FOLDER="${PROJECT_SOURCE_DIR}"
  MENU_FONT="${IMGUI}/misc/fonts/Karla-Regular.ttf"
)
target_link_libraries(app PRIVATE engine::engine imgui)
