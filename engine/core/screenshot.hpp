#pragma once

#include <string>

namespace engine
{

// Saves what has been drawn so far this frame as a PNG in a folder, which is made if
// needed.
// Returns the file's path. Throws std::runtime_error if it cannot be written.
std::string saveScreenshot(const std::string& folder, int width, int height);

} // namespace engine
