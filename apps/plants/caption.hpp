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

// Text over the finished picture, in the window: a small, dim note in the lower right corner, and maybe a question in the lower
// middle with the keys that answer it.
class Overlay
{
public:
    Overlay();
    ~Overlay();
    Overlay(const Overlay&) = delete;
    Overlay& operator=(const Overlay&) = delete;

    // An empty question is for none.
    void draw(const std::string& note, const std::string& question, const std::string& keys, int windowWidth, int windowHeight);

private:
    ImGuiContext* context;
    ImFont* font = nullptr;
};
