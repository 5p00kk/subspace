#include "engine/music/music_synth.hpp"

#include <algorithm>
#include <cmath>

namespace engine
{

static const double twoPi = 6.283185307179586;
static const double secondsPerSample = 1.0 / MusicSynth::sampleRate;
static const double secondsPerChord = 15.0;
static const float chordFade = 4.5f;  // seconds

// Notes are MIDI numbers: 69 is A at 440 Hz, and 12 make an octave.
static const int chordNotes[][5] = {
    {50, 57, 62, 65, 76},  // D minor, with an added ninth
    {46, 53, 62, 65, 69},  // B flat major seventh
    {43, 58, 62, 65, 69},  // G minor ninth
    {45, 52, 60, 64, 74},  // A minor, with an added fourth
    {50, 57, 60, 65, 69},  // D minor seventh
    {53, 57, 60, 67, 72},  // F major ninth
};

// D minor without the two notes that could clash with a chord.
static const int melodyNotes[] = {57, 60, 62, 65, 67, 69, 72, 74, 77, 79, 81};
static const int melodyCount = static_cast<int>(std::size(melodyNotes));

// The same for the gloomy mood: full of half steps and tritones, which never settle.
static const int darkChordNotes[][5] = {
    {50, 56, 62, 65, 73}, {49, 56, 61, 64, 72}, {51, 57, 63, 66, 74},
    {46, 52, 58, 61, 69}, {50, 53, 57, 61, 68}, {44, 50, 59, 63, 65},
};
static_assert(std::size(darkChordNotes) == std::size(chordNotes));
static const int darkMelodyNotes[] = {50, 51, 56, 57, 62, 63, 65, 68, 69, 74, 75};
static_assert(std::size(darkMelodyNotes) == std::size(melodyNotes));

static double frequencyOf(int note)
{
    return 440.0 * std::pow(2.0, (note - 69) / 12.0);
}

MusicSynth::MusicSynth(unsigned seed)
    : random(seed)
{
    // Few and weak overtones make a soft, warm sound.
    const int size = 2048;
    for (int i = 0; i <= size; ++i)
    {
        const double angle = twoPi * i / size;
        wave.push_back(static_cast<float>(std::sin(angle) + 0.28 * std::sin(2.0 * angle) +
                                          0.13 * std::sin(3.0 * angle) + 0.05 * std::sin(4.0 * angle) +
                                          0.03 * std::sin(5.0 * angle)));
    }

    // Lengths without common factors keep the echoes from lining up.
    const std::size_t lengths[] = {1571, 1949, 2333, 2777, 3209, 3673, 4153, 4721};
    for (std::size_t i = 0; i < echoLines.size(); ++i)
    {
        echoLines[i].samples.assign(lengths[i], 0.0f);
    }
}

float MusicSynth::between(float low, float high)
{
    return std::uniform_real_distribution<float>(low, high)(random);
}

float MusicSynth::toneAt(double phase) const
{
    const double place = phase * static_cast<double>(wave.size() - 1);
    const std::size_t index = static_cast<std::size_t>(place);
    const float part = static_cast<float>(place - static_cast<double>(index));
    return wave[index] + (wave[index + 1] - wave[index]) * part;
}

void MusicSynth::setDark(bool dark)
{
    if (dark != gloomy)
    {
        gloomy = dark;
        nextChordTime = time;
        nextPluckTime = time + 2.5;
    }
}

bool MusicSynth::hasSilentChord() const
{
    return std::any_of(chords.begin(), chords.end(), [](const Chord& chord)
    {
        return chord.level <= 0.0f;
    });
}

void MusicSynth::startChord()
{
    // Everything that sounds fades out, and the quietest place takes the new chord.
    // There are enough places that it is silent even after many quick changes of mood.
    ++chordNumber;
    std::size_t quietest = 0;
    for (std::size_t i = 0; i < chords.size(); ++i)
    {
        chords[i].goal = 0.0f;
        if (chords[i].level < chords[quietest].level)
        {
            quietest = i;
        }
    }
    Chord& chord = chords[quietest];
    chord.goal = 1.0f;

    // Always begin at home, then wander.
    const std::size_t choice = chordNumber == 1 ? 0
        : (chordNumber - 1 + (between(0.0f, 1.0f) < 0.3f ? 1 : 0)) % std::size(chordNotes);
    for (std::size_t i = 0; i < chord.tones.size(); ++i)
    {
        Tone& tone = chord.tones[i];
        const double step = frequencyOf((gloomy ? darkChordNotes : chordNotes)[choice][i]) * secondsPerSample;
        const double mistuning = static_cast<double>(gloomy ? between(0.002f, 0.005f) : between(0.0008f, 0.0018f));
        tone.step[0] = step * (1.0 - mistuning);
        tone.step[1] = step * (1.0 + mistuning);
        tone.phase[0] = static_cast<double>(between(0.0f, 0.99f));
        tone.phase[1] = static_cast<double>(between(0.0f, 0.99f));
        tone.swell = static_cast<double>(between(0.0f, 0.99f));
        tone.swellStep = static_cast<double>(between(0.06f, 0.16f)) * secondsPerSample;
    }
}

void MusicSynth::startPluck(int note, float loudness)
{
    Pluck& pluck = plucks[nextPluck];
    nextPluck = (nextPluck + 1) % plucks.size();

    // The loop's length sets the pitch. Smoothing the noise first softens the attack.
    const std::size_t length = static_cast<std::size_t>(std::lround(sampleRate / frequencyOf(note)));
    pluck.loop.resize(length);
    for (float& sample : pluck.loop)
    {
        sample = between(-1.0f, 1.0f);
    }
    for (int pass = 0; pass < 6; ++pass)
    {
        float previous = pluck.loop.back();
        for (float& sample : pluck.loop)
        {
            const float current = sample;
            sample = 0.5f * (current + previous);
            previous = current;
        }
    }
    float mean = 0.0f;
    for (const float sample : pluck.loop)
    {
        mean += sample / static_cast<float>(length);
    }
    float loudest = 1e-6f;
    for (float& sample : pluck.loop)
    {
        sample -= mean;
        loudest = std::max(loudest, std::abs(sample));
    }
    pluck.position = 0;
    pluck.last = 0.0f;
    pluck.level = loudness / loudest;
    pluck.pan = between(0.2f, 0.8f);
}

void MusicSynth::chooseMelody()
{
    // Wander up and down the scale in small steps, with long silences in between.
    const int step = std::uniform_int_distribution<int>(-2, 2)(random);
    melodyStep = std::clamp(melodyStep + (step == 0 ? 1 : step), 0, gloomy ? 5 : melodyCount - 1);
    startPluck((gloomy ? darkMelodyNotes : melodyNotes)[melodyStep], between(0.45f, 1.0f));
    nextPluckTime = time + static_cast<double>(between(0.0f, 1.0f) < 0.45f ? between(0.45f, 1.1f)
                                                                         : between(2.5f, 6.5f)) *
                           (gloomy ? 2.2 : 1.0);
}

MusicSynth::Stereo MusicSynth::playChords()
{
    Stereo out;
    for (Chord& chord : chords)
    {
        const float change = static_cast<float>(secondsPerSample) / chordFade;
        chord.level += std::clamp(chord.goal - chord.level, -change, change);
        if (chord.level <= 0.0f)
        {
            continue;
        }
        const float smooth = chord.level * chord.level * (3.0f - 2.0f * chord.level);
        for (std::size_t i = 0; i < chord.tones.size(); ++i)
        {
            Tone& tone = chord.tones[i];
            const float swell = 0.65f + 0.35f * toneAt(tone.swell) / 1.3f;
            const float loudness = smooth * swell * (i == 4 ? 0.45f : (i == 3 ? 0.7f : 1.0f));
            out.left += loudness * toneAt(tone.phase[0]);
            out.right += loudness * toneAt(tone.phase[1]);
            tone.phase[0] = std::fmod(tone.phase[0] + tone.step[0], 1.0);
            tone.phase[1] = std::fmod(tone.phase[1] + tone.step[1], 1.0);
            tone.swell = std::fmod(tone.swell + tone.swellStep, 1.0);
        }
    }

    // The drone: a low D that breathes slowly under everything.
    dronePhase = std::fmod(dronePhase + frequencyOf(38) * secondsPerSample, 1.0);
    const float drone = (0.75f + 0.25f * static_cast<float>(std::sin(0.21 * time))) * toneAt(dronePhase);
    return {0.055f * out.left + 0.075f * drone, 0.055f * out.right + 0.075f * drone};
}

MusicSynth::Stereo MusicSynth::playPlucks()
{
    Stereo out;
    for (Pluck& pluck : plucks)
    {
        if (pluck.loop.empty())
        {
            continue;
        }
        // Each time round, the sound gets a little duller and weaker.
        float& sample = pluck.loop[pluck.position];
        const float value = sample;
        sample = 0.9975f * (0.5f * value + 0.5f * pluck.last);
        pluck.last = value;
        pluck.position = (pluck.position + 1) % pluck.loop.size();
        out.left += value * pluck.level * (1.0f - pluck.pan);
        out.right += value * pluck.level * pluck.pan;
    }
    return {0.17f * out.left, 0.17f * out.right};
}

MusicSynth::Stereo MusicSynth::playWind()
{
    // Noise through two filters whose pitch drifts, as gusts do.
    const float gust = 0.5f + 0.3f * static_cast<float>(std::sin(0.13 * time)) +
                       0.2f * static_cast<float>(std::sin(0.31 * time + 1.0));
    float out[2];
    for (int ear = 0; ear < 2; ++ear)
    {
        float* state = windState[ear];
        const float noise = between(-1.0f, 1.0f);
        state[0] += (0.020f + 0.050f * gust) * (noise - state[0]);
        state[1] += 0.010f * (state[0] - state[1]);
        out[ear] = (0.02f + 0.07f * gust * gust) * (state[0] - state[1]);
    }
    return {out[0], out[1]};
}

MusicSynth::Stereo MusicSynth::echo(Stereo input)
{
    // Eight delays that feed each other. The mixing below keeps the total energy the
    // same, so only "keep" decides how long the sound lasts.
    const float keep = 0.93f;
    float values[8];
    float sum = 0.0f;
    for (std::size_t i = 0; i < echoLines.size(); ++i)
    {
        EchoLine& line = echoLines[i];
        line.dull += 0.35f * (line.samples[line.position] - line.dull);
        values[i] = line.dull;
        sum += values[i];
    }
    Stereo out;
    for (std::size_t i = 0; i < echoLines.size(); ++i)
    {
        EchoLine& line = echoLines[i];
        const float feed = i % 2 == 0 ? input.left : input.right;
        line.samples[line.position] = 0.5f * feed + keep * (values[i] - 0.25f * sum);
        line.position = (line.position + 1) % line.samples.size();
        (i % 2 == 0 ? out.left : out.right) += (i % 4 < 2 ? 0.5f : -0.5f) * values[i];
    }
    return out;
}

void MusicSynth::render(float* samples, std::size_t frames)
{
    for (std::size_t i = 0; i < frames; ++i)
    {
        if (time >= nextChordTime && hasSilentChord())
        {
            startChord();
            nextChordTime = time + secondsPerChord;
        }
        if (time >= nextPluckTime)
        {
            chooseMelody();
        }

        const Stereo chord = playChords();
        const Stereo pluck = playPlucks();
        const Stereo wind = playWind();
        const Stereo far = echo({0.45f * chord.left + 0.9f * pluck.left,
                                 0.45f * chord.right + 0.9f * pluck.right});
        const float loudness = 2.6f * static_cast<float>(std::min(time / 4.0, 1.0));
        samples[2 * i] = std::tanh(loudness * (0.8f * chord.left + 0.6f * pluck.left + wind.left + far.left));
        samples[2 * i + 1] =
            std::tanh(loudness * (0.8f * chord.right + 0.6f * pluck.right + wind.right + far.right));
        time += secondsPerSample;
    }
}

} // namespace engine
