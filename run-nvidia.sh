#!/bin/sh
# Runs a program on the NVIDIA card instead of the integrated Intel graphics: the app, or
# the one you name, as in "./run-nvidia.sh minimal".
export __NV_PRIME_RENDER_OFFLOAD=1
export __GLX_VENDOR_LIBRARY_NAME=nvidia
export __EGL_VENDOR_LIBRARY_FILENAMES=/usr/share/glvnd/egl_vendor.d/10_nvidia.json
program="${1:-app}"
[ $# -gt 0 ] && shift
exec "$(dirname "$0")/build/bin/$program" "$@"
