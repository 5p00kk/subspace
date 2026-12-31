#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace engine
{

// Red, green and blue for each pixel, from the top row down.
struct Picture
{
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> pixels;
};

// What has been drawn so far this frame.
Picture readScreen(int width, int height);

// Saves it as a PNG in a folder, which is made if needed, and returns the file's path. Needs no
// OpenGL, so another thread can do it. Throws std::runtime_error if it cannot be written.
std::string savePicture(const std::string& folder, const Picture& picture);

// Reads such a file again. Only knows PNGs from savePicture(), and throws std::runtime_error for
// all others.
Picture loadPicture(const std::string& path);

// Saves what has been drawn so far this frame as a PNG in a folder, which is made if
// needed.
// Returns the file's path. Throws std::runtime_error if it cannot be written.
std::string saveScreenshot(const std::string& folder, int width, int height);

} // namespace engine
