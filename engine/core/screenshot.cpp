#include "engine/core/screenshot.hpp"

#include "engine/core/gl.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <stdexcept>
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

std::string saveScreenshot(const std::string& folder, int width, int height)
{
    const std::size_t rowSize = static_cast<std::size_t>(width) * 3;
    Bytes pixels(rowSize * static_cast<std::size_t>(height));
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());

    // OpenGL starts at the bottom row and PNG at the top. Each row starts with a 0,
    // which means "not filtered".
    Bytes rows;
    rows.reserve(pixels.size() + static_cast<std::size_t>(height));
    for (int y = height - 1; y >= 0; --y)
    {
        const auto start = pixels.begin() + static_cast<std::ptrdiff_t>(rowSize) * y;
        rows.push_back(0);
        rows.insert(rows.end(), start, start + static_cast<std::ptrdiff_t>(rowSize));
    }

    Bytes header;
    appendNumber(header, static_cast<std::uint32_t>(width));
    appendNumber(header, static_cast<std::uint32_t>(height));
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

} // namespace engine
