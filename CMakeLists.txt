cmake_minimum_required(VERSION 3.20)
project(engine LANGUAGES CXX)

# The app, example and benchmark are only built when this is the main project, not when
# another project adds the engine with add_subdirectory().
if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
  set(ENGINE_IS_MAIN_PROJECT ON)
else()
  set(ENGINE_IS_MAIN_PROJECT OFF)
endif()
option(ENGINE_BUILD_PROGRAMS "Build the app, the example and the benchmark" ${ENGINE_IS_MAIN_PROJECT})

if(ENGINE_IS_MAIN_PROJECT AND NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

find_package(OpenGL REQUIRED)
find_package(glfw3 REQUIRED)
find_package(glm REQUIRED)
find_package(Threads REQUIRED)

add_subdirectory(engine)

if(ENGINE_BUILD_PROGRAMS)
  set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/bin)
  add_subdirectory(shared)
  add_subdirectory(app)
  add_subdirectory(plants)
  add_executable(minimal examples/minimal.cpp)
  target_link_libraries(minimal PRIVATE engine::engine)
  add_executable(benchmark tools/benchmark.cpp app/scene.cpp)
  target_include_directories(benchmark PRIVATE app)
  target_link_libraries(benchmark PRIVATE engine::engine)
endif()
