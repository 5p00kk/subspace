# subspace

A C++20 / OpenGL 3.3 engine for walking through non-Euclidean spaces. See [apps/minimal/main.cpp](apps/minimal/main.cpp) for a minimal example.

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
```

## Run

From the `subspace` folder:

```sh
./run-nvidia.sh hyperspace   # walk through curved spaces
./run-nvidia.sh plants       # grow a plant, or a slime mold
./run-nvidia.sh minimal      # the smallest example
```

`plants` starts in the corridor. Add `lab1`, `lab2`, `cinema` or `glitch` to start right there.

On other graphics cards, run `build/bin/hyperspace` and so on.
