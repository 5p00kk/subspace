# subspace

A C++20 / OpenGL 3.3 engine for walking through non-Euclidean spaces. See [examples/minimal.cpp](examples/minimal.cpp) for a minimal example.

## Dependencies

```sh
sudo apt install build-essential cmake libglfw3-dev libglm-dev libgl-dev ffmpeg
```

## Build

```sh
git clone --recursive https://github.com/5p00kk/subspace.git
cd subspace
mkdir build && cd build
cmake ..
make -j2
../run-nvidia.sh          # or bin/app on other graphics cards
../run-nvidia.sh plants   # grow a plant from rules (an L-system) and walk around it
```
