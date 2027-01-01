#pragma once

#include <array>
#include <random>

namespace engine
{

enum class Key
{
    Letter,
    Wide,  // Enter, the space bar and the like: deeper
    Light  // one of many in a row, hardly pressed
};

// The keys of an old computer: a small click, the soft knock when the key hits the bottom, and a
// quieter one when it comes back up. Like MusicSynth, it knows nothing about sound cards.
class Keyboard
{
public:
    static constexpr int sampleRate = 48000;

    explicit Keyboard(unsigned seed);

    void press(Key key, float volume);

    // The next sample, the same for both ears.
    float next();

private:
    struct Press
    {
        int sample = sampleRate;  // since it started
        float loudness = 0.0f;
        float pitch = 0.0f;       // of the knock, in hertz
        float release = 0.0f;     // when the key comes back up, in seconds
        float dull = 0.0f;
    };

    float between(float low, float high);

    std::minstd_rand random;
    std::array<Press, 6> presses;  // fast fingers overlap
    std::size_t nextPress = 0;
};

} // namespace engine
