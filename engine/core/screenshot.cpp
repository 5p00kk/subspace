#include "engine/core/screenshot.hpp"

#include "engine/core/gl.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <utility>
#include <vector>

namespace engine
{

using Bytes = std::vector<std::uint8_t>;

static void appendNumber(Bytes& bytes, std::uint32_t value)
{
    for (int shift = 24; shift >= 0; shift -= 8)
    {
        bytes.push_back(static_cast<std::uint8_t>(value >> shift));
    }
}

static std::uint32_t crc32(const Bytes& bytes)
{
    static const std::array<std::uint32_t, 256> table = []
    {
        std::array<std::uint32_t, 256> result{};
        for (std::uint32_t i = 0; i < 256; ++i)
        {
            std::uint32_t value = i;
            for (int bit = 0; bit < 8; ++bit)
            {
                value = (value & 1u) ? 0xEDB88320u ^ (value >> 1) : value >> 1;
            }
            result[i] = value;
        }
        return result;
    }();

    std::uint32_t crc = 0xFFFFFFFFu;
    for (const std::uint8_t byte : bytes)
    {
        crc = table[(crc ^ byte) & 0xFFu] ^ (crc >> 8);
    }
    return ~crc;
}

// A PNG is a list of chunks: length, name, data, checksum.
static void appendChunk(Bytes& png, const std::string& name, const Bytes& data)
{
    Bytes checked(name.begin(), name.end());
    checked.insert(checked.end(), data.begin(), data.end());
    appendNumber(png, static_cast<std::uint32_t>(data.size()));
    png.insert(png.end(), checked.begin(), checked.end());
    appendNumber(png, crc32(checked));
}

// The format requires zlib data, but allows it to be stored without compression.
static Bytes storeAsZlib(const Bytes& data)
{
    Bytes result = {0x78, 0x01};
    std::uint32_t a = 1;
    std::uint32_t b = 0;
    for (std::size_t start = 0; start < data.size(); start += 65535)
    {
        const std::size_t size = std::min<std::size_t>(65535, data.size() - start);
        const bool last = start + size == data.size();
        const std::uint8_t low = static_cast<std::uint8_t>(size & 0xFFu);
        const std::uint8_t high = static_cast<std::uint8_t>(size >> 8);
        result.insert(result.end(), {static_cast<std::uint8_t>(last ? 1 : 0), low, high,
                                     static_cast<std::uint8_t>(~low),
                                     static_cast<std::uint8_t>(~high)});
        for (std::size_t i = start; i < start + size; ++i)
        {
            result.push_back(data[i]);
            a = (a + data[i]) % 65521;
            b = (b + a) % 65521;
        }
    }
    appendNumber(result, (b << 16) | a);
    return result;
}

Picture readScreen(int width, int height)
{
    const std::size_t rowSize = static_cast<std::size_t>(width) * 3;
    Bytes pixels(rowSize * static_cast<std::size_t>(height));
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());

    // OpenGL starts at the bottom row.
    for (int y = 0; y < height / 2; ++y)
    {
        const auto row = pixels.begin() + static_cast<std::ptrdiff_t>(rowSize) * y;
        std::swap_ranges(row, row + static_cast<std::ptrdiff_t>(rowSize), pixels.begin() + static_cast<std::ptrdiff_t>(rowSize) * (height - 1 - y));
    }
    return {width, height, std::move(pixels)};
}

std::string savePicture(const std::string& folder, const Picture& picture)
{
    // Each row starts with a 0, which means "not filtered".
    const std::size_t rowSize = static_cast<std::size_t>(picture.width) * 3;
    Bytes rows;
    rows.reserve(picture.pixels.size() + static_cast<std::size_t>(picture.height));
    for (int y = 0; y < picture.height; ++y)
    {
        const auto start = picture.pixels.begin() + static_cast<std::ptrdiff_t>(rowSize) * y;
        rows.push_back(0);
        rows.insert(rows.end(), start, start + static_cast<std::ptrdiff_t>(rowSize));
    }

    Bytes header;
    appendNumber(header, static_cast<std::uint32_t>(picture.width));
    appendNumber(header, static_cast<std::uint32_t>(picture.height));
    header.insert(header.end(), {8, 2, 0, 0, 0});  // 8 bits per channel, RGB

    Bytes png = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    appendChunk(png, "IHDR", header);
    appendChunk(png, "IDAT", storeAsZlib(rows));
    appendChunk(png, "IEND", {});

    std::filesystem::create_directories(folder);
    char name[64];
    const std::time_t now = std::time(nullptr);
    std::strftime(name, sizeof(name), "engine-%Y-%m-%d-%H%M%S", std::localtime(&now));
    std::string path = folder + "/" + name + ".png";
    for (int copy = 2; std::filesystem::exists(path); ++copy)
    {
        path = folder + "/" + name + "-" + std::to_string(copy) + ".png";
    }

    std::ofstream file(path, std::ios::binary);
    file.write(reinterpret_cast<const char*>(png.data()), static_cast<std::streamsize>(png.size()));
    file.close();
    if (!file)
    {
        throw std::runtime_error("cannot write " + path);
    }
    return path;
}

Picture loadPicture(const std::string& path)
{
    std::ifstream file(path, std::ios::binary);
    const Bytes png((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    const auto check = [&path](bool fine)
    {
        if (!fine)
        {
            throw std::runtime_error("cannot read " + path);
        }
    };
    const auto numberAt = [&png](std::size_t place)
    {
        return std::uint32_t{png[place]} << 24 | std::uint32_t{png[place + 1]} << 16 | std::uint32_t{png[place + 2]} << 8 | std::uint32_t{png[place + 3]};
    };

    // Always in the same places: 8 bytes of signature, the header, and then all of the data.
    check(png.size() > 60 && std::string(png.begin() + 12, png.begin() + 16) == "IHDR" && std::string(png.begin() + 37, png.begin() + 41) == "IDAT");
    const std::uint32_t width = numberAt(16);
    const std::uint32_t height = numberAt(20);
    check(width > 0 && height > 0 && width < 20000 && height < 20000 && png[24] == 8 && png[25] == 2 && png[41] == 0x78 && png[42] == 0x01);
    const std::size_t rowSize = std::size_t{width} * 3;
    Bytes rows;
    rows.reserve((rowSize + 1) * height);
    std::size_t place = 43;
    for (bool last = false; !last;)
    {
        check(place + 5 <= png.size() && png[place] <= 1);  // not compressed
        last = png[place] == 1;
        const std::size_t size = png[place + 1] | std::size_t{png[place + 2]} << 8;
        place += 5;
        check(place + size <= png.size());
        rows.insert(rows.end(), png.begin() + static_cast<std::ptrdiff_t>(place), png.begin() + static_cast<std::ptrdiff_t>(place + size));
        place += size;
    }
    check(rows.size() == (rowSize + 1) * height);

    Picture picture{static_cast<int>(width), static_cast<int>(height), {}};
    picture.pixels.reserve(rowSize * height);
    for (std::size_t y = 0; y < height; ++y)
    {
        const auto start = rows.begin() + static_cast<std::ptrdiff_t>((rowSize + 1) * y);
        check(*start == 0);  // not filtered
        picture.pixels.insert(picture.pixels.end(), start + 1, start + 1 + static_cast<std::ptrdiff_t>(rowSize));
    }
    return picture;
}

std::string saveScreenshot(const std::string& folder, int width, int height)
{
    return savePicture(folder, readScreen(width, height));
}

} // namespace engine
