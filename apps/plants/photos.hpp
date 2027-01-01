#pragma once

#include "engine/core/gl.hpp"
#include "engine/core/screenshot.hpp"
#include "engine/objects/lsystem.hpp"
#include "engine/core/space.hpp"
#include "plants.hpp"

#include <future>
#include <optional>
#include <string>
#include <utility>
#include <vector>

// Everything that it takes to grow a plant once more, and where it stood.
struct PlantRecord
{
    engine::LSystem system;  // with its step and its variation
    Growth growth = Growth::Tree;
    engine::Space space = engine::Space::Flat;
    int place = 0;  // see placeLooks
};

// What is known about a photo: how to grow its plant again, or for all others some names and values.
struct PhotoNotes
{
    std::optional<PlantRecord> plant;
    std::vector<std::pair<std::string, std::string>> facts;
};

// Photos of plants and of other things, and videos of the slime mold. Each one is a PNG or MP4 in a folder, next to a text file of the same name with
// what is known about it. Those from earlier are there from the start.
class Photos
{
public:
    explicit Photos(std::string folder);
    ~Photos();
    Photos(const Photos&) = delete;
    Photos& operator=(const Photos&) = delete;

    // Adds one. It is written on another thread.
    void take(const PhotoNotes& notes, engine::Picture picture);

    // Adds a video that is in the folder already.
    void addVideo(const std::string& path, const PhotoNotes& notes);

    // Call once per frame. Whatever other threads have finished arrives here.
    void update();

    struct Photo
    {
        std::string path;
        std::string date;
        PhotoNotes notes;
    };
    const std::vector<Photo>& all() const;  // the oldest one first

    std::vector<std::size_t> plants() const;  // which of them show a plant that can grow again

    // Deletes both of its files for good.
    void remove(std::size_t index);

    // One of them as a small gray texture, for the terminal. 0 until it is loaded, or if it
    // cannot be.
    GLuint picture(std::size_t index);
    float shape() const;  // how wide that is compared to its height

    // Why the last one could not be saved, loaded or deleted, or empty.
    const std::string& mistake() const;

private:
    void finishSaving();

    std::string folder;
    std::vector<Photo> photos;
    std::future<Photo> saving;
    std::future<engine::Picture> loading;
    std::string wanted;  // the path of what is in the texture, or will be
    bool ready = false;
    GLuint texture = 0;
    float pictureShape = 1.0f;
    std::string problem;
};
