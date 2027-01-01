#pragma once

#include "engine/core/gl.hpp"
#include "photos.hpp"

#include <string>

struct ImGuiContext;
struct ImFont;

// Everything that it takes to grow the plant on a photo again, for the cinema: where, when and from
// which rules. White text on black, as a picture with mipmaps.
class Caption
{
public:
    Caption();
    ~Caption();
    Caption(const Caption&) = delete;
    Caption& operator=(const Caption&) = delete;

    // Writes about one of the photos. Without any it says how to take one.
    void show(const Photos& photos, std::size_t index);

    GLuint picture() const;

private:
    void write(const Photos& photos, std::size_t index);

    ImGuiContext* context;
    ImFont* font = nullptr;
    GLuint texture = 0;
    GLuint framebuffer = 0;
    std::string shown = "nothing yet";
};
