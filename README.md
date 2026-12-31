# engine

A C++20 / OpenGL 3.3 engine for walking through non-Euclidean spaces, with procedural trees, sand, hands and music. Clone it with `git clone --recursive`, build it with `cmake -S . -B build && cmake --build build -j2`, then start the app with `./run-nvidia.sh` (or `build/bin/app` on other graphics cards). To use it in your own program, add this folder with `add_subdirectory`, link to `engine::engine` and start from [examples/minimal.cpp](examples/minimal.cpp).
