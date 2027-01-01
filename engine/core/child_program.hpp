#pragma once

#include <string>
#include <vector>

#include <sys/types.h>

namespace engine
{

// Other programs that work for us, like ffmpeg.
bool isInstalled(const std::string& program);

// Starts one that reads from the file "input" and writes to "output". Below 0 is for nothing to read, and for the
// terminal. Returns -1 if that fails.
pid_t startProgram(const std::vector<std::string>& words, int input = -1, int output = -1);

// Waits until it is done.
bool succeeds(pid_t process);

} // namespace engine
