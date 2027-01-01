#include "photos.hpp"

#include "engine/core/video_player.hpp"
#include "settings.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <optional>
#include <stdexcept>
#include <utility>

using namespace engine;

static std::string textPath(const std::string& picturePath)
{
    return std::filesystem::path(picturePath).replace_extension(".txt").string();
}

// "engine-2026-12-31-151141.png" -> "2026-12-31-151141", which also puts them in order.
static std::string momentOf(const std::string& path)
{
    const std::string name = std::filesystem::path(path).stem().string();
    return name.substr(name.find('-') + 1);
}

// The same -> "2026-12-31 15:11"
static std::string dateOf(const std::string& path)
{
    const std::string moment = momentOf(path);
    return moment.size() < 17 ? moment : moment.substr(0, 10) + " " + moment.substr(11, 2) + ":" + moment.substr(13, 2);
}

// With all digits that matter, so that exactly the same plant grows again.
static std::string exactly(float value)
{
    char text[32];
    std::snprintf(text, sizeof(text), "%.9g", static_cast<double>(value));
    return text;
}

static void writeRecord(const std::string& path, const PlantRecord& plant)
{
    const LSystem& system = plant.system;
    std::ofstream file(path);
    file << "place = " << placeKeys[plant.place] << "\nspace = " << (plant.space == Space::Hyperbolic ? "hyperbolic" : "flat")
         << "\ngrowth = " << (plant.growth == Growth::Mold ? "mold" : "tree") << "\naxiom = " << system.axiom << "\n";
    for (const auto& [symbol, text] : system.rules)
    {
        file << "rule " << symbol << " = " << text << "\n";
    }
    file << "steps = " << system.steps << "\nangle = " << exactly(system.angle) << "\nlength of F = " << exactly(system.step)
         << "\nthickness = " << exactly(system.thickness) << "\nleaf size = " << exactly(system.leafSize)
         << "\nvary length = " << exactly(system.variation.length) << "\nvary angle = " << exactly(system.variation.angle)
         << "\nseed = " << system.variation.seed << "\n";
    file.close();
    if (!file)
    {
        throw std::runtime_error("cannot write " + path);
    }
}

// Empty if there is no such file, or it is about something else.
static std::optional<PlantRecord> readRecord(const std::string& path)
{
    std::ifstream file(path);
    PlantRecord plant;
    LSystem& system = plant.system;
    std::string line;
    while (std::getline(file, line))
    {
        // A rule may be for any symbol, even for "=".
        const std::string rule = "rule ";
        const std::size_t middle = line.find(" = ", line.starts_with(rule) ? rule.size() + 1 : 0);
        if (middle == std::string::npos)
        {
            continue;
        }
        const std::string name = line.substr(0, middle);
        const std::string value = line.substr(middle + 3);
        const float number = std::strtof(value.c_str(), nullptr);
        if (name.starts_with(rule) && name.size() == rule.size() + 1)
        {
            system.rules[name.back()] = value;
        }
        else if (name == "axiom") { system.axiom = value; }
        else if (name == "steps") { system.steps = std::clamp(std::atoi(value.c_str()), 0, 10); }
        else if (name == "angle") { system.angle = number; }
        else if (name == "length of F") { system.step = number; }
        else if (name == "thickness") { system.thickness = number; }
        else if (name == "leaf size") { system.leafSize = number; }
        else if (name == "vary length") { system.variation.length = number; }
        else if (name == "vary angle") { system.variation.angle = number; }
        else if (name == "seed") { system.variation.seed = static_cast<unsigned>(std::strtoul(value.c_str(), nullptr, 10)); }
        else if (name == "space") { plant.space = value == "hyperbolic" ? Space::Hyperbolic : Space::Flat; }
        else if (name == "growth") { plant.growth = value == "mold" ? Growth::Mold : Growth::Tree; }
        else if (name == "place")
        {
            const auto found = std::find(std::begin(placeKeys), std::end(placeKeys), value);
            plant.place = found == std::end(placeKeys) ? 0 : static_cast<int>(found - std::begin(placeKeys));
        }
    }
    const bool usable = !system.axiom.empty() && system.step >= 0.0f && system.thickness > 0.0f && system.leafSize > 0.0f;
    return usable ? std::optional(plant) : std::nullopt;
}

static const std::string factsTitle = "facts";  // the first line of a file that is not about a plant

static void writeNotes(const std::string& path, const PhotoNotes& notes)
{
    if (notes.plant)
    {
        writeRecord(path, *notes.plant);
        return;
    }
    std::ofstream file(path);
    file << factsTitle << "\n";
    for (const auto& [name, value] : notes.facts)
    {
        file << name << " = " << value << "\n";
    }
    file.close();
    if (!file)
    {
        throw std::runtime_error("cannot write " + path);
    }
}

// Empty if it is not a photo of ours.
static std::optional<PhotoNotes> readNotes(const std::string& path)
{
    std::ifstream file(path);
    std::string line;
    PhotoNotes notes;
    if (!std::getline(file, line) || line != factsTitle)
    {
        notes.plant = readRecord(path);
        return notes.plant ? std::optional(notes) : std::nullopt;
    }
    while (std::getline(file, line))
    {
        if (const std::size_t middle = line.find(" = "); middle != std::string::npos)
        {
            notes.facts.emplace_back(line.substr(0, middle), line.substr(middle + 3));
        }
    }
    return notes;
}

// Smaller, gray, and with all of the brightness that the screen has.
static Picture makeSmall(const Picture& large)
{
    const int width = std::min(large.width, 822);
    const int height = std::max(large.height * width / large.width, 1);
    Picture small{width, height, {}};
    small.pixels.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
    std::array<int, 256> counts{};
    for (int y = 0; y < height; ++y)
    {
        const int top = y * large.height / height;
        const int bottom = std::max((y + 1) * large.height / height, top + 1);
        for (int x = 0; x < width; ++x)
        {
            const int left = x * large.width / width;
            const int right = std::max((x + 1) * large.width / width, left + 1);
            int sum = 0;
            for (int row = top; row < bottom; ++row)
            {
                for (int column = left; column < right; ++column)
                {
                    const std::uint8_t* pixel = &large.pixels[3 * (static_cast<std::size_t>(row) * static_cast<std::size_t>(large.width) + static_cast<std::size_t>(column))];
                    sum += 3 * pixel[0] + 6 * pixel[1] + pixel[2];
                }
            }
            const int gray = sum / (10 * (bottom - top) * (right - left));
            small.pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)] = static_cast<std::uint8_t>(gray);
            ++counts[static_cast<std::size_t>(gray)];
        }
    }

    // The darkest and the brightest hundredth may be cut off.
    const int few = width * height / 100;
    int dark = 0;
    int light = 255;
    for (int sum = counts[0]; sum < few && dark < 254; sum += counts[static_cast<std::size_t>(++dark)]) {}
    for (int sum = counts[255]; sum < few && light > dark + 1; sum += counts[static_cast<std::size_t>(--light)]) {}
    for (std::uint8_t& pixel : small.pixels)
    {
        // The screen shows this as light, so the middle has to be darker than in a picture.
        const float part = std::clamp(static_cast<float>(pixel - dark) / static_cast<float>(light - dark), 0.0f, 1.0f);
        pixel = static_cast<std::uint8_t>(165.0f * part * part);
    }
    return small;
}

Photos::Photos(std::string newFolder)
    : folder(std::move(newFolder))
{
    std::error_code ignored;  // there may be no folder yet
    for (const auto& entry : std::filesystem::directory_iterator(folder, ignored))
    {
        const std::string path = entry.path().string();
        if (entry.path().extension() == ".png")
        {
            if (const std::optional<PhotoNotes> notes = readNotes(textPath(path)))
            {
                photos.push_back({path, dateOf(path), *notes});
            }
        }
        else if (const std::string name = entry.path().filename().string(); isVideo(name) && name.starts_with("mold-") && !name.ends_with(".pictures.mp4"))
        {
            photos.push_back({path, dateOf(path), readNotes(textPath(path)).value_or(PhotoNotes{std::nullopt, {{"Biome", "Slime mold"}}})});
        }
    }
    std::sort(photos.begin(), photos.end(), [](const Photo& a, const Photo& b) { return momentOf(a.path) < momentOf(b.path); });
}

Photos::~Photos()
{
    glDeleteTextures(1, &texture);
}

void Photos::take(const PhotoNotes& notes, Picture picture)
{
    finishSaving();  // names are given one after the other
    problem.clear();
    saving = std::async(std::launch::async, [folder = folder, notes, picture = std::move(picture)]
    {
        const std::string path = savePicture(folder, picture);
        writeNotes(textPath(path), notes);
        return Photo{path, dateOf(path), notes};
    });
}

void Photos::addVideo(const std::string& path, const PhotoNotes& notes)
{
    try
    {
        writeNotes(textPath(path), notes);
    }
    catch (const std::exception& error)
    {
        problem = error.what();  // it can be watched all the same
    }
    photos.push_back({path, dateOf(path), notes});
}

void Photos::finishSaving()
{
    if (!saving.valid())
    {
        return;
    }
    try
    {
        photos.push_back(saving.get());
        std::printf("saved %s\n", photos.back().path.c_str());
        std::fflush(stdout);
    }
    catch (const std::exception& error)
    {
        problem = error.what();
        std::fprintf(stderr, "error: %s\n", error.what());
    }
}

template <typename Result>
static bool isDone(const std::future<Result>& result)
{
    return result.valid() && result.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
}

void Photos::update()
{
    if (isDone(saving))
    {
        finishSaving();
    }
    if (!isDone(loading))
    {
        return;
    }
    try
    {
        const Picture small = loading.get();
        if (texture == 0)
        {
            glGenTextures(1, &texture);
        }
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, small.width, small.height, 0, GL_RED, GL_UNSIGNED_BYTE, small.pixels.data());
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        const GLint gray[] = {GL_RED, GL_RED, GL_RED, GL_ONE};
        glTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_RGBA, gray);
        pictureShape = static_cast<float>(small.width) / static_cast<float>(small.height);
        ready = true;
    }
    catch (const std::exception& error)
    {
        problem = error.what();
    }
}

const std::vector<Photos::Photo>& Photos::all() const
{
    return photos;
}

std::vector<std::size_t> Photos::plants() const
{
    std::vector<std::size_t> numbers;
    for (std::size_t i = 0; i < photos.size(); ++i)
    {
        if (photos[i].notes.plant)
        {
            numbers.push_back(i);
        }
    }
    return numbers;
}

void Photos::remove(std::size_t index)
{
    const std::string path = photos.at(index).path;
    std::error_code error;
    std::filesystem::remove(path, error);
    if (!error)
    {
        std::filesystem::remove(textPath(path), error);
    }
    if (error)
    {
        problem = "cannot delete it: " + error.message();
        return;
    }
    photos.erase(photos.begin() + static_cast<std::ptrdiff_t>(index));
}

GLuint Photos::picture(std::size_t index)
{
    const std::string& path = photos.at(index).path;
    if (path != wanted && !loading.valid())
    {
        wanted = path;
        ready = false;
        problem.clear();
        loading = std::async(std::launch::async, [path] { return makeSmall(loadPicture(path)); });
    }
    return ready && path == wanted ? texture : 0;
}

float Photos::shape() const
{
    return pictureShape;
}

const std::string& Photos::mistake() const
{
    return problem;
}
