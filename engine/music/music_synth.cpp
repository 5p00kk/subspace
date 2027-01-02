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

// And for the moon: open, dark chords that hardly move.
static const int deepChordNotes[][5] = {
    {38, 57, 62, 64, 69},  // D minor ninth, without its third
    {38, 53, 60, 64, 69},  // F major seventh over D
    {34, 53, 58, 62, 69},  // B flat major seventh
    {38, 57, 60, 65, 76},  // D minor seventh
    {43, 53, 58, 62, 69},  // G minor ninth
    {33, 52, 57, 62, 67},  // A minor seventh, with a fourth
};
static_assert(std::size(deepChordNotes) == std::size(chordNotes));

// And for the temple: fifths and seconds, which are neither sad nor happy.
static const int templeChordNotes[][5] = {
    {38, 57, 62, 64, 69},  // D, with a second
    {43, 55, 62, 69, 74},  // G, with a second
    {45, 57, 62, 64, 76},  // A, with a fourth
    {38, 54, 57, 64, 69},  // D major ninth
    {47, 54, 57, 62, 64},  // B minor, with a fourth
    {43, 59, 62, 66, 69},  // G major ninth
};
static_assert(std::size(templeChordNotes) == std::size(chordNotes));

// What the trumpet in the cinema plays: D minor with the blue note between G and A.
static const int hornNotes[] = {62, 65, 67, 68, 69, 72, 74, 77};
static const int hornCount = static_cast<int>(std::size(hornNotes));

static const double velvetStepSeconds = 60.0 / 58.0 / 3.0;  // 58 beats a minute
static const long velvetBar = 12;  // steps
static const double deepStepSeconds = 60.0 / 76.0 / 4.0;  // 76 beats a minute
static const double synthStepSeconds = 60.0 / 84.0 / 4.0;  // 84 beats a minute

static double frequencyOf(int note)
{
    return 440.0 * std::pow(2.0, (note - 69) / 12.0);
}

MusicSynth::MusicSynth(unsigned seed)
    : random(seed),
      breakBeat(seed + 1),
      machine(seed + 2)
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

    for (std::vector<float>& ear : repeats)
    {
        ear.assign(static_cast<std::size_t>(3.0 * deepStepSeconds * sampleRate), 0.0f);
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
        nextCallTime = time + 25.0;
        nextBowlTime = time + 2.0;
        nextGongTime = time + 24.0;
        callsLeft = 0;
        beepsLeft = 0;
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
    const std::size_t choice = mood == Mood::Velvet ? static_cast<std::size_t>(synthStep / (2 * velvetBar)) % std::size(chordNotes)  // in order, so that the bass knows what comes
        : chordNumber == 1 ? 0
        : (chordNumber - 1 + (mood != Mood::Rainy && between(0.0f, 1.0f) < 0.3f ? 1 : 0)) % std::size(chordNotes);
    const auto& notes = gloomy ? darkChordNotes : (mood == Mood::Rainy ? rainyChordNotes : (mood == Mood::Deep ? deepChordNotes : (mood == Mood::Temple ? templeChordNotes : chordNotes)));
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
    if (mood == Mood::Broken)
    {
        Beep& beep = beeps[nextBeep];
        nextBeep = (nextBeep + 1) % beeps.size();
        beep.step = frequencyOf(notes[melodyStep]) * secondsPerSample;
        beep.time = 0.0f;
        beep.level = between(0.45f, 1.0f);
        beep.pan = between(0.2f, 0.8f);
        beepsLeft = between(0.0f, 1.0f) < 0.22f ? std::uniform_int_distribution<int>(2, 4)(random) : 0;
        nextBeepTime = time + 0.11;
    }
    else
    {
        startPluck(notes[melodyStep], between(0.45f, 1.0f));
    }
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
    float squares[2] = {};
    const double squareWidth = 0.5 + 0.22 * std::sin(twoPi * time / 7.0);
    for (Chord& chord : chords)
    {
        const float change = static_cast<float>(secondsPerSample) / (mood == Mood::Synthetic ? 0.8f : (mood == Mood::Velvet ? 1.8f : (mood == Mood::Temple ? 8.0f : chordFade)));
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
            if (synthetic > 0.0f || velvet > 0.0f)
            {
                saws[0] += loudness * sawAt(tone.phase[0], tone.step[0]);
                saws[1] += loudness * sawAt(tone.phase[1], tone.step[1]);
            }
            if (broken > 0.0f)
            {
                squares[0] += loudness * pulseAt(tone.phase[0], tone.step[0], squareWidth);
                squares[1] += loudness * pulseAt(tone.phase[1], tone.step[1], squareWidth);
            }
            tone.phase[0] = std::fmod(tone.phase[0] + tone.step[0], 1.0);
            tone.phase[1] = std::fmod(tone.phase[1] + tone.step[1], 1.0);
            tone.swell = std::fmod(tone.swell + tone.swellStep, 1.0);
        }
    }

    // Dark strings for the velvet mood: the same notes, very dull, and trembling a little.
    if (velvet > 0.0f)
    {
        const float cutoff = 0.030f + 0.014f * static_cast<float>(std::sin(twoPi * time / 23.0));
        for (int ear = 0; ear < 2; ++ear)
        {
            stringState[ear][0] += cutoff * (saws[ear] - stringState[ear][0]);
            stringState[ear][1] += cutoff * (stringState[ear][0] - stringState[ear][1]);
        }
        const float shiver = 1.0f + 0.10f * static_cast<float>(std::sin(twoPi * 4.6 * time));
        out.left += velvet * (1.15f * shiver * stringState[0][1] - 0.45f * out.left);
        out.right += velvet * (1.15f * shiver * stringState[1][1] - 0.45f * out.right);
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

    // For the broken mood they are half square waves, behind a filter that slowly opens and closes.
    if (broken > 0.0f)
    {
        const float cutoff = 0.15f + 0.08f * static_cast<float>(std::sin(twoPi * time / 31.0));
        for (int ear = 0; ear < 2; ++ear)
        {
            squareState[ear][0] += cutoff * (squares[ear] - squareState[ear][0]);
            squareState[ear][1] += cutoff * (squareState[ear][0] - squareState[ear][1]);
        }
        out.left += broken * (0.46f * squareState[0][1] - 0.72f * out.left);
        out.right += broken * (0.46f * squareState[1][1] - 0.72f * out.right);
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
        startPing(pitch, pitch * between(1.0f, 1.5f), between(0.02f, 0.07f), 0.0015f + 0.014f * near * near * near * near,
                  between(0.0f, 1.0f));
        nextDropTime = time + static_cast<double>(-std::log(between(0.001f, 1.0f)) / 2.5f);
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
                  frog ? 0.006f : 0.0045f, callPan);
        --callsLeft;
        nextCallTime = time + static_cast<double>(callsLeft == 0 ? between(35.0f, 80.0f)
                                                                 : (frog ? 0.09f : between(0.13f, 0.24f)));
    }

    // Steady rain is a hiss without its lowest part, over a dull rumble on the leaves.
    const float heavy = 0.34f + 0.06f * static_cast<float>(std::sin(0.17 * time));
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
    return {rain * out[0], rain * out[1]};
}

// Starts what belongs to the next sixteenth note.
void MusicSynth::startJungleStep()
{
    const long bar = synthStep / 16;
    const long inBar = synthStep % 16;
    const long inTwo = synthStep % 32;
    if (synthStep % 128 == 0)
    {
        startChord();
    }

    // The break comes out of the rain, dull at first, and then it rolls on and on. Nothing ever stops or
    // jumps out, so that it is good to think to: every 32 bars it only gets duller for a while.
    const long part = bar % 32;
    const bool coming = bar < 8;
    const bool calm = part >= 28 && !coming;
    const bool full = bar >= 4;
    breakGoal = bar < 1 ? 0.0f : coming ? 0.8f : 1.0f;
    breakOpenGoal = coming ? 0.06f + 0.03f * static_cast<float>(bar) : calm ? 0.16f : 0.65f;
    breakBeat.startStep(synthStep);

    // The chords float, and every second time they pulse along with the break.
    const bool pulses = !coming && part / 8 % 2 == 1;
    chordGateGoal = !pulses || inBar % 4 == 0 || inBar % 4 == 3 ? 1.0f : 0.50f;

    // The bass takes its time: half as fast as the drums, long notes, and it slides.
    static const struct { int step; int above; float lasts; } notes[] = {{0, 0, 0.60f}, {10, 0, 0.30f}, {16, 0, 0.60f}, {26, 7, 0.30f}};
    for (const auto& note : notes)
    {
        if (full && note.step == inTwo)
        {
            int root = heldNotes[0];
            while (root > 38)
            {
                root -= 12;
            }
            rootGoal = frequencyOf(root + note.above) * secondsPerSample;
            if (note.step % 16 == 0)
            {
                rootStep = 1.25 * rootGoal;
            }
            rootTime = 0.0f;
            rootLasts = note.lasts;
            rootLevel = note.step % 16 == 0 ? 1.0f : 0.8f;
        }
    }
    ++synthStep;
}

MusicSynth::Stereo MusicSynth::playDrums()
{
    if (rain <= 0.0f)
    {
        chordGate = 1.0f;
        return {};
    }
    if (mood == Mood::Rainy && time >= nextStepTime)
    {
        startJungleStep();
        nextStepTime += BreakBeat::stepSeconds;
    }
    if (mood != Mood::Rainy)
    {
        chordGateGoal = 1.0f;
    }
    chordGate += 0.004f * (chordGateGoal - chordGate);

    const float passed = static_cast<float>(secondsPerSample);
    breakLevel += 0.0006f * (breakGoal - breakLevel);
    breakOpen += 0.0004f * (breakOpenGoal - breakOpen);
    const float beat = breakLevel * breakBeat.next();
    breakState[0] += breakOpen * (beat - breakState[0]);
    breakState[1] += breakOpen * (breakState[0] - breakState[1]);
    const float drums = breakState[1];
    breakLoud += (std::abs(drums) > breakLoud ? 0.01f : 0.00025f) * (std::abs(drums) - breakLoud);

    rootStep += 0.0006 * (rootGoal - rootStep);
    rootPhase = std::fmod(rootPhase + rootStep, 1.0);
    const float turn = static_cast<float>(twoPi * rootPhase);
    const float string = std::tanh(1.2f * (std::sin(turn) + 0.30f * std::sin(2.0f * turn) + 0.12f * std::sin(3.0f * turn)));
    const float wanted = rootLevel * std::min(rootTime / 0.010f, 1.0f) * (rootTime < rootLasts ? 1.0f : std::exp(-(rootTime - rootLasts) / 0.09f));
    rootState += 0.006f * (wanted - rootState);
    rootTime += passed;
    const float bass = 0.095f * rootState * string;
    return {rain * (0.160f * drums + bass), rain * (0.160f * drums + bass)};
}

MusicSynth::Stereo MusicSynth::playPings()
{
    float out[2] = {};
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
    return {out[0], out[1]};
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

// Starts what belongs to the next sixteenth note.
void MusicSynth::startDeepStep()
{
    const long bar = synthStep / 16;
    const long inBar = synthStep % 16;
    if (synthStep % 64 == 0)
    {
        startChord();
    }

    // The bass waits for four bars and the drums for eight. Later both rest now and then.
    const long part = bar % 40;
    bassShare = part >= 4 && part < 36 ? 1.0f : 0.0f;
    drumShare = part >= 8 && part < 32 && part % 16 != 15 ? 1.0f : 0.0f;

    // A line of notes that keeps running in circles, some louder and some sliding into the next.
    static const int line[] = {0, 0, 12, 0, 7, 0, 3, 12, 0, 10, 0, 7, 0, 12, 3, 5};
    static const bool rests[] = {false, false, false, true, false, false, false, false, true, false, false, false, true, false, false, false};
    const long place = (synthStep + (bar / 4 % 2) * 3) % 16;
    if (!rests[place])
    {
        const int home = 50;  // D
        acidGoal = frequencyOf(home + line[place]) * secondsPerSample;
        const bool slides = place % 5 == 1;
        if (!slides)
        {
            acidStep = acidGoal;
            acidTime = 0.0f;
        }
        acidAccent = place % 7 == 2 ? 1.0f : 0.0f;
    }

    // A deep note, and one more that pushes into the next bar.
    if (inBar == 0 || inBar == 6 || (inBar == 11 && bar % 2 == 1))
    {
        const int root = heldNotes[0] < 36 ? heldNotes[0] : heldNotes[0] - 12;
        subStep = frequencyOf(inBar == 11 ? root + 7 : root) * secondsPerSample;
        subTime = 0.0f;
    }

    if (inBar == 0 || inBar == 10 || (inBar == 7 && bar % 4 == 3))
    {
        kickTime = 0.0f;
        kickPhase = 0.0;
        kickLevel = inBar == 0 ? 1.0f : 0.7f;
    }
    if (inBar == 8)
    {
        snareTime = 0.0f;
    }
    if (inBar % 4 == 2 || between(0.0f, 1.0f) < 0.22f)
    {
        hatTime = 0.0f;
        hatLevel = inBar % 4 == 2 ? 1.0f : between(0.2f, 0.5f);
    }

    // Drops that fall into the water, and now and then a glassy note far away.
    if (between(0.0f, 1.0f) < 0.10f)
    {
        const float pitch = between(500.0f, 1500.0f);
        startPing(pitch, pitch * between(1.3f, 1.9f), between(0.04f, 0.09f), between(0.008f, 0.030f), between(0.1f, 0.9f));
    }
    if (synthStep % 4 == 0 && between(0.0f, 1.0f) < 0.20f)
    {
        const int step = std::uniform_int_distribution<int>(-2, 2)(random);
        melodyStep = std::clamp(melodyStep + (step == 0 ? 1 : step), 3, melodyCount - 1);
        const float pitch = static_cast<float>(frequencyOf(melodyNotes[melodyStep]));
        const float pan = between(0.2f, 0.8f);
        startPing(pitch, pitch, 2.6f, 0.030f, pan);
        startPing(2.0f * pitch, 2.0f * pitch, 1.1f, 0.008f, 1.0f - pan);
    }
    ++synthStep;
}

MusicSynth::Stereo MusicSynth::playDeep()
{
    const float passed = static_cast<float>(secondsPerSample);
    const float change = passed / 3.0f;
    deep += std::clamp((mood == Mood::Deep ? 1.0f : 0.0f) - deep, -change, change);
    if (deep <= 0.0f)
    {
        return {};
    }
    if (mood == Mood::Deep && time >= nextStepTime)
    {
        startDeepStep();
        nextStepTime += deepStepSeconds;
    }

    // The bubbling line: a saw through four filters in a row, whose output is fed back. How far
    // they open drifts over a minute or so.
    acidStep += 0.0009 * (acidGoal - acidStep);
    acidPhase = std::fmod(acidPhase + acidStep, 1.0);
    const float drift = 0.5f - 0.5f * static_cast<float>(std::cos(twoPi * time / 53.0)) * static_cast<float>(std::cos(twoPi * time / 19.0));
    const float cutoff = 170.0f + 620.0f * drift + (260.0f + 900.0f * drift) * (1.0f + 0.8f * acidAccent) * std::exp(-acidTime / 0.11f);
    const float open = 1.0f - std::exp(-6.2832f * cutoff * passed);
    float value = std::tanh(sawAt(acidPhase, acidStep) - (2.4f + 0.8f * drift) * acidState[3]);
    for (float& state : acidState)
    {
        state += open * (value - state);
        value = state;
    }
    const float acid = 2.6f * value * std::min(acidTime / 0.006f, 1.0f) * std::exp(-acidTime / 0.34f) * (0.8f + 0.4f * acidAccent);

    subPhase = std::fmod(subPhase + subStep, 1.0);
    const float sub = std::tanh(1.4f * static_cast<float>(std::sin(twoPi * subPhase))) * std::min(subTime / 0.02f, 1.0f) * std::exp(-subTime / 0.75f);

    // Soft drums.
    kickPhase += static_cast<double>(43.0f + 75.0f * std::exp(-kickTime / 0.035f)) * secondsPerSample;
    const float kick = kickLevel * static_cast<float>(std::sin(twoPi * kickPhase)) * std::min(kickTime / 0.003f, 1.0f) * std::exp(-kickTime / 0.17f);
    const float noise = between(-1.0f, 1.0f);
    snareState[0] += 0.22f * (noise - snareState[0]);
    snareState[1] += 0.05f * (snareState[0] - snareState[1]);
    const float snare = (snareState[0] - snareState[1]) * std::min(snareTime / 0.002f, 1.0f) * std::exp(-snareTime / 0.075f);
    hatState += 0.5f * (noise - hatState);
    const float hat = hatLevel * (noise - hatState) * std::exp(-hatTime / 0.028f);

    for (float* since : {&acidTime, &subTime, &kickTime, &snareTime, &hatTime})
    {
        *since += passed;
    }

    // What the line and the snare send comes back three steps later, in the other ear, and duller.
    const float back[2] = {repeats[0][repeatPosition], repeats[1][repeatPosition]};
    for (int ear = 0; ear < 2; ++ear)
    {
        repeatState[ear] += 0.20f * (back[1 - ear] - repeatState[ear]);
    }
    repeats[0][repeatPosition] = 0.55f * acid + 0.35f * drumShare * snare + 0.58f * repeatState[0];
    repeats[1][repeatPosition] = 0.58f * repeatState[1];
    repeatPosition = (repeatPosition + 1) % repeats[0].size();

    const float middle = 0.085f * bassShare * sub + drumShare * (0.150f * kick + 0.075f * snare);
    const float side = drumShare * 0.012f * hat;
    return {deep * (middle + 0.070f * acid + 0.075f * back[0] + 0.7f * side), deep * (middle + 0.070f * acid + 0.075f * back[1] + 1.3f * side)};
}

// Starts what belongs to the next third of a beat.
void MusicSynth::startVelvetStep()
{
    const long bar = synthStep / velvetBar;
    const long inBar = synthStep % velvetBar;
    const long inChord = synthStep % (2 * velvetBar);
    const auto chance = [this](float share)
    {
        return between(0.0f, 1.0f) < share;
    };
    if (inChord == 0)
    {
        startChord();
    }

    // The guitar: low notes of the chord, one after the other, that are left to ring. Some are
    // missing each time, and at the end of a chord it may fall down a step into the next one.
    static const int picked[] = {0, -1, -1, 1, -1, 2, 3, -1, -1, -1, -1, 1, 4, -1, -1, 2, -1, -1, 1, -1, -1, -1, -1, -1};
    const int which = picked[inChord];
    if (which >= 0 && (inChord == 0 || chance(bar / 8 % 2 == 1 ? 0.35f : 0.82f)))
    {
        const int note = heldNotes[which] - (which > 1 ? 12 : 0);
        startPluck(note < 43 && which > 0 ? note + 12 : note, inChord == 0 ? 1.0f : between(0.55f, 0.85f));
    }
    if (inChord == 21 && chance(0.5f))
    {
        startPluck(heldNotes[0] + 3, 0.6f);
    }

    // Every eight bars it changes from a dream to a street at night and back.
    const bool night = bar / 8 % 2 == 1;

    // A double bass that takes its time in the dream, and walks at night. The last step of a chord
    // is just above the next one.
    const int root = heldNotes[0] > 45 ? heldNotes[0] - 12 : heldNotes[0];
    const int next = chordNotes[static_cast<std::size_t>(synthStep / (2 * velvetBar) + 1) % std::size(chordNotes)][0];
    const bool leads = inChord == 21;
    if (inBar == 0 || (night && inBar % 3 == 0) || (inBar == 6 && chance(0.75f)) || leads)
    {
        static const int walk[] = {0, 7, 12, 7, 0, 7, 10, 0};
        const int note = leads ? (next > 45 ? next - 12 : next) + 1 : night ? root + walk[inChord / 3] : inBar == 0 ? root : root + 7;
        doubleStep = frequencyOf(note) * secondsPerSample;
        doubleTime = 0.0f;
        doublePhase = 0.0;
        doubleLevel = inBar == 0 ? 1.0f : 0.75f;
    }

    // At night a trumpet with a mute plays short phrases. The last note of each belongs to the
    // chord, and is held. In between it listens to its own echo.
    if (night && inChord == 2)
    {
        hornNotesLeft = std::uniform_int_distribution<int>(3, 6)(random);
    }
    if (hornNotesLeft > 0 && (inBar == 2 || inBar == 3 || inBar == 5 || inBar == 6 || inBar == 9 || inBar == 11))
    {
        const int step = std::uniform_int_distribution<int>(-2, 2)(random);
        hornNote = std::clamp(hornNote + (step == 0 ? -1 : step), 0, hornCount - 1);
        --hornNotesLeft;
        int note = hornNotes[hornNote];
        if (hornNotesLeft == 0)
        {
            const auto fits = [this](int wanted)
            {
                return std::any_of(std::begin(heldNotes), std::end(heldNotes), [wanted](int held) { return (wanted - held) % 12 == 0; });
            };
            while (!fits(note))
            {
                --note;
            }
        }
        hornGoal = frequencyOf(note) * secondsPerSample;
        if (hornWanted <= 0.0f)
        {
            hornStep = 0.955 * hornGoal;  // it reaches for the first one from below
            hornTime = 0.0f;
        }
        hornWanted = between(0.75f, 1.0f);
    }
    else if (hornNotesLeft == 0 && (inChord == 19 || !night))
    {
        hornWanted = 0.0f;
    }

    // Brushes sweep on the second and the fourth beat, and a cymbal swings in between. They wait
    // for four bars, and at night somebody snaps their fingers.
    if (bar >= 4)
    {
        if (inBar == 3 || inBar == 9)
        {
            brushTime = 0.0f;
            if (night)
            {
                fingerTime = 0.0f;
            }
        }
        if (inBar % 3 == 0 || inBar == 5 || inBar == 11)
        {
            rideTime = 0.0f;
            rideLevel = (inBar % 3 == 0 ? 0.65f : 1.0f) * between(0.7f, 1.0f);
        }
    }

    // A vibraphone dreams on top, high notes of the chord with long silences.
    if (!night && bar >= 2 && bar % 4 != 3 && (inBar == 2 || inBar == 3 || inBar == 6 || inBar == 8) && chance(0.33f))
    {
        const int note = heldNotes[std::uniform_int_distribution<int>(1, 4)(random)] + 12;
        const float pitch = static_cast<float>(frequencyOf(note));
        const float pan = between(0.3f, 0.7f);
        const float loudness = between(0.024f, 0.040f);
        startPing(pitch, pitch, 3.6f, loudness, pan);
        startPing(4.0f * pitch, 4.0f * pitch, 0.9f, 0.16f * loudness, pan);
    }
    ++synthStep;
}

MusicSynth::Stereo MusicSynth::playVelvet()
{
    const float passed = static_cast<float>(secondsPerSample);
    const float change = passed / 2.5f;
    velvet += std::clamp((mood == Mood::Velvet ? 1.0f : 0.0f) - velvet, -change, change);
    if (velvet <= 0.0f)
    {
        return {};
    }
    if (mood == Mood::Velvet && time >= nextStepTime)
    {
        startVelvetStep();
        nextStepTime += velvetStepSeconds;
    }

    // The bass is round, and growls for a moment when the string is plucked.
    doublePhase = std::fmod(doublePhase + doubleStep * (1.0 + 0.012 * std::exp(-static_cast<double>(doubleTime) / 0.05)), 1.0);
    const float turn = static_cast<float>(twoPi * doublePhase);
    const float growl = std::exp(-doubleTime / 0.16f);
    const float string = std::sin(turn) + (0.22f + 0.40f * growl) * std::sin(2.0f * turn) + 0.22f * growl * std::sin(3.0f * turn);
    const float bass = doubleLevel * string * std::min(doubleTime / 0.012f, 1.0f) * std::exp(-doubleTime / 0.95f);

    const float noise = between(-1.0f, 1.0f);
    brushState[0] += 0.34f * (noise - brushState[0]);
    brushState[1] += 0.09f * (brushState[0] - brushState[1]);
    const float sweep = std::min(brushTime / 0.07f, 1.0f) * std::exp(-brushTime / 0.16f);
    const float brush = sweep * (brushState[0] - brushState[1]);
    rideState += 0.55f * (noise - rideState);
    const float ride = rideLevel * (noise - rideState) * std::min(rideTime / 0.002f, 1.0f) * std::exp(-rideTime / 0.12f);

    // The trumpet: a narrow pulse that the mute squeezes through two nasal filters, with a little
    // breath. The longer a note is held, the more it trembles.
    hornLevel += (hornWanted > hornLevel ? 9.0f : 3.2f) * passed * (hornWanted - hornLevel);
    hornStep += 0.00045 * (hornGoal - hornStep);
    const double vibrato = 0.006 * static_cast<double>(std::clamp((hornTime - 0.5f) / 1.2f, 0.0f, 1.0f)) * std::sin(twoPi * 4.9 * time);
    const double hornNow = hornStep * (1.0 + vibrato);
    hornPhase = std::fmod(hornPhase + hornNow, 1.0);
    const float blown = 0.5f * sawAt(hornPhase, hornNow) + 0.35f * pulseAt(hornPhase, hornNow, 0.22) + 0.10f * noise;
    const float pitches[] = {780.0f, 1500.0f + 500.0f * hornLevel};
    float horn = 0.0f;
    for (int i = 0; i < 2; ++i)
    {
        const float speed = 2.0f * std::sin(3.14159f * pitches[i] * passed);
        float* state = hornState + 2 * i;
        state[0] += speed * state[1];
        state[1] += speed * (blown - state[0] - 0.8f * state[1]);
        horn += (i == 0 ? 0.75f : 0.42f) * state[1];
    }
    horn *= hornLevel * hornLevel;
    hornTime += passed;

    // Two fingers: noise through a filter that rings.
    const float ring = 2.0f * std::sin(3.14159f * 1650.0f * passed);
    fingerState[0] += ring * fingerState[1];
    fingerState[1] += ring * (noise * std::exp(-fingerTime / 0.010f) * (fingerTime < 0.1f ? 1.0f : 0.0f) - fingerState[0] - 0.32f * fingerState[1]);
    for (float* since : {&doubleTime, &brushTime, &rideTime, &fingerTime})
    {
        *since += passed;
    }

    const float middle = 0.085f * bass + 0.055f * fingerState[0] + 0.050f * horn;
    return {velvet * (middle + 0.060f * brush + 0.007f * ride), velvet * (middle + 0.045f * brush + 0.012f * ride)};
}

void MusicSynth::strike(float pitch, bool gong, float loudness)
{
    // How the tones of a bowl and of a gong lie above the lowest one, how loud they are, and how
    // many seconds they last.
    static const float bowlTones[Bowl::toneCount][3] = {{1.0f, 1.0f, 15.0f}, {2.76f, 0.52f, 9.0f}, {5.15f, 0.20f, 4.5f}, {8.05f, 0.075f, 2.3f},
                                                        {11.4f, 0.030f, 1.2f}, {15.1f, 0.012f, 0.6f}, {2.0f, 0.05f, 6.0f}};
    static const float gongTones[Bowl::toneCount][3] = {{1.0f, 1.0f, 17.0f}, {1.49f, 0.55f, 14.0f}, {2.03f, 0.60f, 11.0f}, {2.74f, 0.34f, 8.0f},
                                                        {3.43f, 0.26f, 6.0f}, {4.61f, 0.15f, 4.0f}, {6.27f, 0.08f, 2.6f}};
    Bowl& bowl = bowls[nextBowl];
    nextBowl = (nextBowl + 1) % bowls.size();
    bowl = {};
    bowl.rings = true;
    bowl.swell = gong ? 0.55f : 0.02f;
    bowl.pan = gong ? between(0.42f, 0.58f) : between(0.22f, 0.78f);
    for (int i = 0; i < Bowl::toneCount; ++i)
    {
        const float* tone = gong ? gongTones[i] : bowlTones[i];
        const double step = static_cast<double>(pitch * tone[0]) * secondsPerSample;
        const double beat = static_cast<double>(between(0.25f, 0.65f)) * secondsPerSample;  // the two are this far apart
        bowl.step[i][0] = step - beat;
        bowl.step[i][1] = step + beat;
        bowl.level[i] = loudness * tone[1] * between(0.8f, 1.1f);
        bowl.fade[i] = static_cast<float>(std::exp(-3.0 * secondsPerSample / static_cast<double>(tone[2])));
    }
}

MusicSynth::Stereo MusicSynth::playTemple()
{
    const float passed = static_cast<float>(secondsPerSample);
    const float change = passed / 3.0f;
    temple += std::clamp((mood == Mood::Temple ? 1.0f : 0.0f) - temple, -change, change);
    if (temple <= 0.0f)
    {
        for (Bowl& bowl : bowls)
        {
            bowl.rings = false;
        }
        return {};
    }
    if (mood == Mood::Temple && time >= nextBowlTime)
    {
        // Mostly one alone, and sometimes a smaller one answers.
        static const int notes[] = {50, 57, 55, 62, 50, 64};
        const int note = notes[std::uniform_int_distribution<std::size_t>(0, std::size(notes) - 1)(random)];
        strike(static_cast<float>(frequencyOf(note)), false, between(0.055f, 0.090f));
        nextBowlTime = time + static_cast<double>(between(0.0f, 1.0f) < 0.3f ? between(3.5f, 5.5f) : between(13.0f, 27.0f));
    }
    if (mood == Mood::Temple && time >= nextGongTime)
    {
        strike(static_cast<float>(frequencyOf(38)) * between(0.985f, 1.0f), true, between(0.11f, 0.14f));
        nextGongTime = time + static_cast<double>(between(65.0f, 120.0f));
        nextBowlTime = std::max(nextBowlTime, time + 9.0);  // it is left alone
    }

    Stereo out;
    for (Bowl& bowl : bowls)
    {
        if (!bowl.rings)
        {
            continue;
        }
        float sides[2] = {};
        float loudest = 0.0f;
        for (int i = 0; i < Bowl::toneCount; ++i)
        {
            const float there = i == 0 ? std::min(bowl.time / 0.012f, 1.0f) : 1.0f - std::exp(-bowl.time / (bowl.swell * (0.3f + 0.25f * static_cast<float>(i))));
            const float first = static_cast<float>(std::sin(twoPi * bowl.phase[i][0]));
            const float second = static_cast<float>(std::sin(twoPi * bowl.phase[i][1]));
            sides[0] += there * bowl.level[i] * (0.62f * first + 0.38f * second);
            sides[1] += there * bowl.level[i] * (0.38f * first + 0.62f * second);
            bowl.phase[i][0] = std::fmod(bowl.phase[i][0] + bowl.step[i][0], 1.0);
            bowl.phase[i][1] = std::fmod(bowl.phase[i][1] + bowl.step[i][1], 1.0);
            bowl.level[i] *= bowl.fade[i];
            loudest = std::max(loudest, bowl.level[i]);
        }
        bowl.time += passed;
        bowl.rings = loudest > 1e-5f;
        out.left += 2.0f * (1.0f - bowl.pan) * sides[0];
        out.right += 2.0f * bowl.pan * sides[1];
    }
    return {temple * out.left, temple * out.right};
}

// The melody of the broken mood.
MusicSynth::Stereo MusicSynth::playBroken()
{
    const float passed = static_cast<float>(secondsPerSample);
    const float change = passed / 3.0f;
    broken += std::clamp((mood == Mood::Broken ? 1.0f : 0.0f) - broken, -change, change);
    if (broken <= 0.0f)
    {
        return {};
    }
    if (beepsLeft > 0 && time >= nextBeepTime)
    {
        // The same note once more, and weaker.
        Beep& last = beeps[(nextBeep + beeps.size() - 1) % beeps.size()];
        last.time = 0.0f;
        last.level *= 0.72f;
        --beepsLeft;
        nextBeepTime += 0.11;
    }
    Stereo out;
    for (Beep& beep : beeps)
    {
        if (beep.time > 4.0f)
        {
            continue;
        }
        beep.phase = std::fmod(beep.phase + beep.step, 1.0);
        const float opening = 0.13f + 0.20f * std::exp(-beep.time / 0.15f);
        beep.state[0] += opening * (pulseAt(beep.phase, beep.step, 0.5) - beep.state[0]);
        beep.state[1] += opening * (beep.state[0] - beep.state[1]);
        const float value = beep.level * beep.state[1] * std::min(beep.time / 0.006f, 1.0f) * std::exp(-beep.time / 0.55f);
        beep.time += passed;
        out.left += value * (1.0f - beep.pan);
        out.right += value * beep.pan;
    }
    return {0.10f * broken * out.left, 0.10f * broken * out.right};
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
        const bool stepByStep = mood == Mood::Synthetic || mood == Mood::Deep || mood == Mood::Velvet || mood == Mood::Rainy;  // then everything starts on the beat
        if (!stepByStep && time >= nextChordTime && hasSilentChord())
        {
            startChord();
            nextChordTime = time + (mood == Mood::Temple ? 26.0 : secondsPerChord);
        }
        if (!stepByStep && mood != Mood::Temple && time >= nextPluckTime)
        {
            chooseMelody();
        }

        const Stereo rainfall = playRain();
        const Stereo drumming = playDrums();
        const Stereo synths = playSynthesizers();
        const Stereo slow = playDeep();
        const Stereo smoky = playVelvet();
        const Stereo ringing = playTemple();
        const Stereo beeping = playBroken();
        const Stereo drops = playPings();  // of all of them, so it comes after them
        const Stereo wet = {rainfall.left + drops.left, rainfall.right + drops.right};
        Stereo chord = quieter(playChords(), (1.0f - 0.4f * deep - 0.15f * rain) * chordGate * (1.0f - rain * std::min(0.9f * breakLoud, 0.5f)));  // leaves room for the rest

        // The machine plays the chords and the melody of the broken mood. The echo after it stays whole, and fills the gaps.
        if (broken > 0.0f)
        {
            Stereo played = {chord.left + 1.3f * beeping.left, chord.right + 1.3f * beeping.right};
            machine.process(played.left, played.right);
            chord = {(1.0f - broken) * chord.left + broken * played.left, (1.0f - broken) * chord.right + broken * played.right};
        }

        // The amplifier of the guitar trembles.
        const float tremble = 1.0f - velvet * (0.36f + 0.36f * static_cast<float>(std::sin(twoPi * 5.1 * time)));
        const Stereo pluck = quieter(playPlucks(), tremble * (1.0f + 0.9f * velvet));
        const Stereo wind = quieter(playWind(), (1.0f - synthetic) * (1.0f - velvet) * (1.0f - broken) * (1.0f - 0.5f * temple));  // there is none indoors
        const Stereo far = echo({0.45f * chord.left + 0.9f * pluck.left + (0.25f + 1.1f * deep + 1.0f * velvet) * wet.left + 0.45f * synths.left + 0.16f * slow.left + 0.35f * smoky.left + 0.40f * ringing.left + 0.10f * drumming.left + 0.55f * beeping.left,
                                 0.45f * chord.right + 0.9f * pluck.right + (0.25f + 1.1f * deep + 1.0f * velvet) * wet.right + 0.45f * synths.right + 0.16f * slow.right + 0.35f * smoky.right + 0.40f * ringing.right + 0.10f * drumming.right + 0.55f * beeping.right});
        const float loudness = (2.6f - 0.9f * synthetic - 0.8f * deep) * static_cast<float>(std::min(time / 4.0, 1.0));
        samples[2 * i] = std::tanh(loudness * (0.8f * chord.left + 0.6f * pluck.left + wind.left + wet.left + synths.left + slow.left + smoky.left + ringing.left + drumming.left + far.left));
        samples[2 * i + 1] =
            std::tanh(loudness * (0.8f * chord.right + 0.6f * pluck.right + wind.right + wet.right + synths.right + slow.right + smoky.right + ringing.right + drumming.right + far.right));
        time += secondsPerSample;
    }
}

} // namespace engine
