#!/bin/sh
# Runs an app on the NVIDIA card instead of the integrated Intel graphics: hyperspace,
# plants, physarum or minimal. Without a name it runs hyperspace.
export __NV_PRIME_RENDER_OFFLOAD=1
export __GLX_VENDOR_LIBRARY_NAME=nvidia
export __EGL_VENDOR_LIBRARY_FILENAMES=/usr/share/glvnd/egl_vendor.d/10_nvidia.json
program="${1:-hyperspace}"
[ $# -gt 0 ] && shift
exec "$(dirname "$0")/build/bin/$program" "$@"
