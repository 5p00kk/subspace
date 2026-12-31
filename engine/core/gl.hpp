#pragma once

// The single place that pulls in OpenGL. GL_GLEXT_PROTOTYPES exposes the modern
// functions, which libGL exports directly on Linux. Windows would need a loader.
#define GL_GLEXT_PROTOTYPES
#define GLFW_INCLUDE_GLEXT
#include <GLFW/glfw3.h>
