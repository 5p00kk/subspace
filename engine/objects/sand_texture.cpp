#include "engine/objects/sand_texture.hpp"

#include <algorithm>
#include <cmath>

namespace engine
{

static float hash(int x, int y, unsigned seed)
{
    std::uint32_t h = static_cast<std::uint32_t>(x) * 374761393u +
                      static_cast<std::uint32_t>(y) * 668265263u + seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return static_cast<float>(h & 0xFFFFFFu) / 16777215.0f;
}

// Smooth random bumps from 0 to 1 that repeat after "period" steps.
static float noise(float x, float y, int period, unsigned seed)
{
    const float cellX = std::floor(x);
    const float cellY = std::floor(y);
    const auto smooth = [](float t)
    {
        return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
    };
    const float fx = smooth(x - cellX);
    const float fy = smooth(y - cellY);
    const auto corner = [&](int dx, int dy)
    {
        const int ix = ((static_cast<int>(cellX) + dx) % period + period) % period;
        const int iy = ((static_cast<int>(cellY) + dy) % period + period) % period;
        return hash(ix, iy, seed);
    };
    const float low = corner(0, 0) + (corner(1, 0) - corner(0, 0)) * fx;
    const float high = corner(0, 1) + (corner(1, 1) - corner(0, 1)) * fx;
    return low + (high - low) * fy;
}

// Several layers of noise, each finer and weaker. x and y run from 0 to 1.
static float layeredNoise(float x, float y, int period, int layers, unsigned seed)
{
    float sum = 0.0f;
    float weight = 0.5f;
    float total = 0.0f;
    for (int i = 0; i < layers; ++i)
    {
        const float scale = static_cast<float>(period);
        sum += weight * noise(x * scale, y * scale, period, seed + static_cast<unsigned>(i));
        total += weight;
        weight *= 0.5f;
        period *= 2;
    }
    return sum / total;
}

// Turns heights (in units) into a texture, "width" units across.
static SandTexture finish(int size, float width, const std::vector<float>& height,
                          const std::vector<float>& shade, float heightRange)
{
    const auto at = [&](int x, int y)
    {
        return height[static_cast<std::size_t>(((y + size) % size) * size + (x + size) % size)];
    };
    const auto toByte = [](float value)
    {
        return static_cast<std::uint8_t>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255.0f));
    };

    SandTexture texture;
    texture.size = size;
    const float step = 2.0f * width / static_cast<float>(size);
    for (int y = 0; y < size; ++y)
    {
        for (int x = 0; x < size; ++x)
        {
            const float slopeX = (at(x + 1, y) - at(x - 1, y)) / step;
            const float slopeY = (at(x, y + 1) - at(x, y - 1)) / step;
            const std::size_t index = static_cast<std::size_t>(y * size + x);
            texture.pixels.push_back(toByte(0.5f - 0.5f * slopeX));
            texture.pixels.push_back(toByte(0.5f - 0.5f * slopeY));
            texture.pixels.push_back(toByte(shade[index]));
            texture.pixels.push_back(toByte(height[index] / heightRange));
        }
    }
    return texture;
}

SandTexture makeSandRipples()
{
    const int size = 1024;
    const float crest = 0.035f;  // units
    std::vector<float> height;
    std::vector<float> shade;
    for (int iy = 0; iy < size; ++iy)
    {
        for (int ix = 0; ix < size; ++ix)
        {
            const float x = static_cast<float>(ix) / static_cast<float>(size);
            const float y = static_cast<float>(iy) / static_cast<float>(size);

            // Waves across the wind. Noise bends them and makes them fork and fade.
            const float bend = 3.2f * layeredNoise(x, y, 4, 3, 11) + 0.35f * layeredNoise(x, y, 24, 2, 17);
            float phase = 9.0f * x + 32.0f * y + bend;
            phase -= std::floor(phase);

            // A long gentle slope up and a short steep one down, as wind makes them.
            const float ridge = phase < 0.68f ? phase / 0.68f : (1.0f - phase) / 0.32f;
            const float rounded = ridge * ridge * (3.0f - 2.0f * ridge);
            const float strength = 0.35f + 0.65f * std::clamp(2.2f * layeredNoise(x, y, 5, 3, 23) - 0.6f, 0.0f, 1.0f);
            height.push_back(crest * rounded * strength);
            shade.push_back(layeredNoise(x, y, 3, 6, 31));
        }
    }
    return finish(size, 12.0f, height, shade, crest);
}

SandTexture makeSandGrains()
{
    const int size = 1024;
    std::vector<float> height;
    std::vector<float> shade;
    for (int iy = 0; iy < size; ++iy)
    {
        for (int ix = 0; ix < size; ++ix)
        {
            const float x = static_cast<float>(ix) / static_cast<float>(size);
            const float y = static_cast<float>(iy) / static_cast<float>(size);
            const float fine = noise(x * 340.0f, y * 340.0f, 340, 41);
            const float coarse = noise(x * 150.0f, y * 150.0f, 150, 43);
            const float lumps = layeredNoise(x, y, 12, 3, 47);
            height.push_back(0.0016f * fine + 0.0022f * coarse + 0.010f * lumps);

            // Mostly even, with a few dark and a few bright grains.
            const float grain = noise(x * 340.0f, y * 340.0f, 340, 53);
            float value = 0.5f + 0.35f * (fine - 0.5f);
            value -= 0.35f * std::clamp((0.16f - grain) * 9.0f, 0.0f, 1.0f);
            value += 0.40f * std::clamp((grain - 0.86f) * 9.0f, 0.0f, 1.0f);
            shade.push_back(value);
        }
    }
    return finish(size, 1.5f, height, shade, 0.014f);
}

} // namespace engine
