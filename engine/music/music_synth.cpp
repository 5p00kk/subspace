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

// And for the rain: soft, jazzy sevenths and ninths.
static const int rainyChordNotes[][5] = {
    {50, 57, 60, 64, 65},  // D minor ninth
    {43, 53, 59, 64, 69},  // G ninth, with an added sixth
    {48, 55, 59, 64, 67},  // C major seventh
    {45, 52, 60, 64, 67},  // A minor seventh
    {41, 52, 57, 60, 67},  // F major ninth
    {52, 55, 59, 62, 66},  // E minor ninth
};
static_assert(std::size(rainyChordNotes) == std::size(chordNotes));
static const int rainyMelodyNotes[] = {57, 60, 62, 64, 67, 69, 72, 74, 76, 79, 81};
static_assert(std::size(rainyMelodyNotes) == std::size(melodyNotes));

static const double synthStepSeconds = 60.0 / 84.0 / 4.0;  // 84 beats a minute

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

void MusicSynth::setMood(Mood newMood)
{
    if (newMood != mood)
    {
        mood = newMood;
        nextChordTime = time;
        nextPluckTime = time + 2.5;
        nextCallTime = time + 6.0;
        callsLeft = 0;
        synthStep = 0;
        nextStepTime = time;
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
    const bool gloomy = mood == Mood::Gloomy;
    const std::size_t choice = chordNumber == 1 ? 0
        : (chordNumber - 1 + (between(0.0f, 1.0f) < 0.3f ? 1 : 0)) % std::size(chordNotes);
    const auto& notes = gloomy ? darkChordNotes : (mood == Mood::Rainy ? rainyChordNotes : chordNotes);
    for (std::size_t i = 0; i < chord.tones.size(); ++i)
    {
        heldNotes[i] = notes[choice][i];
        Tone& tone = chord.tones[i];
        const double step = frequencyOf(notes[choice][i]) * secondsPerSample;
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
    const bool gloomy = mood == Mood::Gloomy;
    const int(&notes)[std::size(melodyNotes)] =
        gloomy ? darkMelodyNotes : (mood == Mood::Rainy ? rainyMelodyNotes : melodyNotes);
    const int step = std::uniform_int_distribution<int>(-2, 2)(random);
    melodyStep = std::clamp(melodyStep + (step == 0 ? 1 : step), 0, gloomy ? 5 : melodyCount - 1);
    if (mood == Mood::Synthetic)
    {
        // The same melody, but on a synthesizer, and it hurries more.
        leadStep = frequencyOf(notes[melodyStep]) * secondsPerSample;
        leadTime = 0.0f;
        nextPluckTime = time + synthStepSeconds * (between(0.0f, 1.0f) < 0.65f ? 4.0 : 14.0) - 0.01;
        return;
    }
    startPluck(notes[melodyStep], between(0.45f, 1.0f));
    nextPluckTime = time + static_cast<double>(between(0.0f, 1.0f) < 0.45f ? between(0.45f, 1.1f)
                                                                         : between(2.5f, 6.5f)) *
                           (gloomy ? 2.2 : 1.0);
}

// Rounds off a jump at phase 0, which would add false notes.
static float jumpAt(double phase, double step)
{
    if (phase < step)
    {
        const double t = phase / step;
        return static_cast<float>(2.0 * t - t * t - 1.0);
    }
    if (phase > 1.0 - step)
    {
        const double t = (phase - 1.0) / step;
        return static_cast<float>(t * t + 2.0 * t + 1.0);
    }
    return 0.0f;
}

// High for the share "width" of every wave, and low for the rest.
static float pulseAt(double phase, double step, double width)
{
    const double middle = 2.0 * width - 1.0;
    return static_cast<float>((phase < width ? 1.0 : -1.0) - middle) + jumpAt(phase, step) -
           jumpAt(std::fmod(phase + 1.0 - width, 1.0), step);
}

// Rises in a straight line and drops back: full of overtones.
static float sawAt(double phase, double step)
{
    return static_cast<float>(2.0 * phase - 1.0) - jumpAt(phase, step);
}

MusicSynth::Stereo MusicSynth::playChords()
{
    Stereo out;
    float saws[2] = {};
    for (Chord& chord : chords)
    {
        const float change = static_cast<float>(secondsPerSample) / (mood == Mood::Synthetic ? 0.8f : chordFade);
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
            if (synthetic > 0.0f)
            {
                saws[0] += loudness * sawAt(tone.phase[0], tone.step[0]);
                saws[1] += loudness * sawAt(tone.phase[1], tone.step[1]);
            }
            tone.phase[0] = std::fmod(tone.phase[0] + tone.step[0], 1.0);
            tone.phase[1] = std::fmod(tone.phase[1] + tone.step[1], 1.0);
            tone.swell = std::fmod(tone.swell + tone.swellStep, 1.0);
        }
    }

    // On synthesizers the same chords are sharper. A filter slowly opens and closes, and
    // they duck on every beat.
    if (synthetic > 0.0f)
    {
        const float opening = 0.5f - 0.5f * static_cast<float>(std::cos(twoPi * time / (128.0 * synthStepSeconds)));
        const float cutoff = 0.04f + 0.09f * opening;
        const double beat = static_cast<double>((synthStep + 3) % 4) + 1.0 - (nextStepTime - time) / synthStepSeconds;
        const float duck = 1.0f - 0.35f * static_cast<float>(std::exp(-1.1 * std::max(beat, 0.0)));
        for (int ear = 0; ear < 2; ++ear)
        {
            padState[ear][0] += cutoff * (saws[ear] - padState[ear][0]);
            padState[ear][1] += cutoff * (padState[ear][0] - padState[ear][1]);
        }
        out.left += synthetic * (0.95f * duck * padState[0][1] - out.left);
        out.right += synthetic * (0.95f * duck * padState[1][1] - out.right);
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

void MusicSynth::startPing(float pitch, float endPitch, float seconds, float loudness, float pan)
{
    Ping& ping = pings[nextPing];
    nextPing = (nextPing + 1) % pings.size();
    const double samples = static_cast<double>(seconds) * sampleRate;
    ping.phase = 0.0;
    ping.step = static_cast<double>(pitch) * secondsPerSample;
    ping.bend = static_cast<double>(endPitch - pitch) * secondsPerSample / samples;
    ping.level = loudness;
    ping.fade = static_cast<float>(std::exp(-5.0 / samples));  // nearly silent after "seconds"
    ping.pan = pan;
}

MusicSynth::Stereo MusicSynth::playRain()
{
    const float change = static_cast<float>(secondsPerSample) / 3.0f;
    rain += std::clamp((mood == Mood::Rainy ? 1.0f : 0.0f) - rain, -change, change);
    if (rain <= 0.0f)
    {
        return {};
    }

    if (time >= nextDropTime)
    {
        // Most drops are small and far away.
        const float near = between(0.0f, 1.0f);
        const float pitch = between(700.0f, 2600.0f);
        startPing(pitch, pitch * between(1.0f, 1.5f), between(0.02f, 0.07f), 0.004f + 0.035f * near * near * near * near,
                  between(0.0f, 1.0f));
        nextDropTime = time + static_cast<double>(-std::log(between(0.001f, 1.0f)) / 16.0f);
    }
    if (time >= nextCallTime)
    {
        // A bird whistles a few quick notes, or a frog croaks.
        if (callsLeft == 0)
        {
            frog = between(0.0f, 1.0f) < 0.45f;
            callsLeft = std::uniform_int_distribution<int>(2, frog ? 9 : 5)(random);
            callPitch = frog ? between(420.0f, 700.0f) : between(1700.0f, 2900.0f);
            callPan = between(0.1f, 0.9f);
        }
        startPing(callPitch, callPitch * (frog ? 0.8f : between(0.8f, 1.3f)), frog ? 0.07f : 0.16f,
                  frog ? 0.012f : 0.009f, callPan);
        --callsLeft;
        nextCallTime = time + static_cast<double>(callsLeft == 0 ? between(7.0f, 18.0f)
                                                                 : (frog ? 0.09f : between(0.13f, 0.24f)));
    }

    // Steady rain is a hiss without its lowest part, over a dull rumble on the leaves.
    const float heavy = 0.8f + 0.2f * static_cast<float>(std::sin(0.17 * time));
    float out[2];
    for (int ear = 0; ear < 2; ++ear)
    {
        float* state = rainState[ear];
        const float noise = between(-1.0f, 1.0f);
        state[0] += 0.45f * (noise - state[0]);
        state[1] += 0.10f * (state[0] - state[1]);
        state[2] += 0.02f * (noise - state[2]);
        out[ear] = heavy * (0.030f * (state[0] - state[1]) + 0.055f * state[2]);
    }
    for (Ping& ping : pings)
    {
        if (ping.level < 1e-5f)
        {
            continue;
        }
        const float value = ping.level * static_cast<float>(std::sin(twoPi * ping.phase));
        ping.phase = std::fmod(ping.phase + ping.step, 1.0);
        ping.step += ping.bend;
        ping.level *= ping.fade;
        out[0] += value * (1.0f - ping.pan);
        out[1] += value * ping.pan;
    }
    return {rain * out[0], rain * out[1]};
}

// Starts the notes of the next sixteenth note.
void MusicSynth::startSynthStep()
{
    if (synthStep % 64 == 0)
    {
        startChord();
    }
    if (time >= nextPluckTime)
    {
        chooseMelody();
    }

    // A sequence that keeps running through the notes of the chord. Its length does not fit
    // into a bar, so it never settles down.
    static const int order[] = {0, 2, 3, 1, 4, 2, 0, 3, 2, 4, 1, 3};
    static const int octaves[] = {0, 0, 12, 0, 0, 12, 12};
    if (synthStep % 2 == 0)
    {
        const long count = synthStep / 2;
        const int note = heldNotes[order[count % 12]] + octaves[count % 7];
        sequenceStep = frequencyOf(note) * secondsPerSample;
        sequenceTime = 0.0f;
    }

    // The bass answers between the beats.
    if (synthStep % 4 == 2)
    {
        const int low = heldNotes[0] > 47 ? heldNotes[0] - 12 : heldNotes[0];
        bassStep = frequencyOf(synthStep % 16 == 14 ? low + 12 : low) * secondsPerSample;
        bassTime = 0.0f;
    }
    ++synthStep;
}

MusicSynth::Stereo MusicSynth::playSynthesizers()
{
    const float change = static_cast<float>(secondsPerSample) / 1.5f;
    synthetic += std::clamp((mood == Mood::Synthetic ? 1.0f : 0.0f) - synthetic, -change, change);
    if (synthetic <= 0.0f)
    {
        return {};
    }
    if (mood == Mood::Synthetic && time >= nextStepTime)
    {
        startSynthStep();
        nextStepTime += synthStepSeconds;
    }
    const float passed = static_cast<float>(secondsPerSample);

    // The sequence: a saw through a filter that rings where it cuts off, and closes again
    // after every note. How far it opens changes slowly.
    sequencePhase = std::fmod(sequencePhase + sequenceStep, 1.0);
    const float opening = 0.5f + 0.5f * static_cast<float>(std::sin(0.23 * time));
    const float cutoff = 300.0f + 450.0f * opening + (350.0f + 700.0f * opening) * std::exp(-sequenceTime / 0.10f);
    const float speed = 2.0f * std::sin(3.14159f * cutoff * passed);
    sequenceState[0] += speed * sequenceState[1];
    sequenceState[1] += speed * (sawAt(sequencePhase, sequenceStep) - sequenceState[0] - 0.70f * sequenceState[1]);
    const float sequence = sequenceState[0] * std::min(sequenceTime / 0.008f, 1.0f) * std::exp(-sequenceTime / 0.22f);

    bassPhase = std::fmod(bassPhase + bassStep, 1.0);
    const float bassCutoff = 0.02f + 0.07f * std::exp(-bassTime / 0.05f);
    bassState[0] += bassCutoff * (sawAt(bassPhase, bassStep) - bassState[0]);
    bassState[1] += bassCutoff * (bassState[0] - bassState[1]);
    const float bass = bassState[1] * std::min(bassTime / 0.015f, 1.0f) * std::exp(-bassTime / 0.28f);

    // The melody: a pulse wave whose width keeps changing.
    leadPhase = std::fmod(leadPhase + leadStep, 1.0);
    const double width = 0.5 + 0.3 * std::sin(1.9 * time);
    leadState += 0.22f * (pulseAt(leadPhase, leadStep, width) - leadState);
    const float lead = leadState * std::min(leadTime / 0.01f, 1.0f) * std::exp(-leadTime / 0.35f);

    sequenceTime += passed;
    bassTime += passed;
    leadTime += passed;

    // The sequence wanders from ear to ear.
    const float side = 0.35f * static_cast<float>(std::sin(0.7 * time));
    const float middle = 0.15f * bass + 0.028f * lead;
    return {synthetic * (middle + 0.055f * (1.0f - side) * sequence),
            synthetic * (middle + 0.055f * (1.0f + side) * sequence)};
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

MusicSynth::Stereo MusicSynth::quieter(Stereo sound, float share)
{
    return {share * sound.left, share * sound.right};
}

void MusicSynth::render(float* samples, std::size_t frames)
{
    for (std::size_t i = 0; i < frames; ++i)
    {
        const bool stepByStep = mood == Mood::Synthetic;  // then everything starts on the beat
        if (!stepByStep && time >= nextChordTime && hasSilentChord())
        {
            startChord();
            nextChordTime = time + secondsPerChord;
        }
        if (!stepByStep && time >= nextPluckTime)
        {
            chooseMelody();
        }

        const Stereo wet = playRain();
        const Stereo synths = playSynthesizers();
        const Stereo chord = playChords();
        const Stereo pluck = playPlucks();
        const Stereo wind = quieter(playWind(), 1.0f - synthetic);  // there is none indoors
        const Stereo far = echo({0.45f * chord.left + 0.9f * pluck.left + 0.25f * wet.left + 0.45f * synths.left,
                                 0.45f * chord.right + 0.9f * pluck.right + 0.25f * wet.right + 0.45f * synths.right});
        const float loudness = (2.6f - 0.9f * synthetic) * static_cast<float>(std::min(time / 4.0, 1.0));
        samples[2 * i] = std::tanh(loudness * (0.8f * chord.left + 0.6f * pluck.left + wind.left + wet.left + synths.left + far.left));
        samples[2 * i + 1] =
            std::tanh(loudness * (0.8f * chord.right + 0.6f * pluck.right + wind.right + wet.right + synths.right + far.right));
        time += secondsPerSample;
    }
}

} // namespace engine
