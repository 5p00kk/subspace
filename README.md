# subspace

A C++20 / OpenGL 3.3 engine for walking through non-Euclidean spaces. See [examples/minimal.cpp](examples/minimal.cpp) for a minimal example.

## Build

```sh
git clone --recursive https://github.com/5p00kk/subspace.git
cd subspace
cmake -S . -B build
cmake --build build -j2
./run-nvidia.sh   # or build/bin/app on other graphics cards
```
