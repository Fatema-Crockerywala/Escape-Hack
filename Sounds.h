#pragma once
#include <raylib.h>
#include <vector>
#include <cmath>
#include <cstdlib>

// Retro sound effects generated in code, so the game needs no audio files.

enum class Shape { Sine, Square, Triangle, Noise };

// One sound segment: pitch slides from f0 to f1 Hz over `dur` seconds
struct Note {
    float f0, f1, dur;
    Shape shape;
    float vol;
};

inline Sound SynthSound(const std::vector<Note>& notes) {
    const int rate = 44100;
    std::vector<short> samples;
    for (const Note& n : notes) {
        int count = (int)(n.dur * rate);
        double phase = 0.0;
        for (int i = 0; i < count; i++) {
            float t = (float)i / count;
            float freq = n.f0 + (n.f1 - n.f0) * t;
            phase += freq / rate;
            phase -= std::floor(phase);

            float v = 0.0f;
            switch (n.shape) {
                case Shape::Sine:     v = sinf(2.0f * PI * (float)phase); break;
                case Shape::Square:   v = phase < 0.5 ? 1.0f : -1.0f; break;
                case Shape::Triangle: v = 4.0f * fabsf((float)phase - 0.5f) - 1.0f; break;
                case Shape::Noise:    v = (rand() / (float)RAND_MAX) * 2.0f - 1.0f; break;
            }

            // Quick fade-in (no clicks) and a smooth fade-out
            float attack = std::fmin(1.0f, i / (rate * 0.004f));
            float release = powf(1.0f - t, 1.3f);
            samples.push_back((short)(v * attack * release * n.vol * 32767.0f));
        }
    }

    Wave wave = {};
    wave.frameCount = (unsigned int)samples.size();
    wave.sampleRate = rate;
    wave.sampleSize = 16;
    wave.channels = 1;
    wave.data = samples.data();
    return LoadSoundFromWave(wave); // Copies the samples, so the vector can go away
}

struct GameSounds {
    Sound move, invalid, key, unlock, cache, emp, decoy, spotted, caught, win, click;
    bool ready = false;
    bool muted = false;

    void load() {
        ready = IsAudioDeviceReady();
        if (!ready) return;
        move    = SynthSound({{620, 900, 0.07f, Shape::Sine, 0.35f}});
        invalid = SynthSound({{200, 150, 0.12f, Shape::Square, 0.12f}});
        key     = SynthSound({{660, 660, 0.07f, Shape::Triangle, 0.4f}, {880, 880, 0.07f, Shape::Triangle, 0.4f},
                              {1320, 1320, 0.16f, Shape::Triangle, 0.4f}});
        unlock  = SynthSound({{300, 900, 0.22f, Shape::Square, 0.12f}, {900, 1200, 0.1f, Shape::Sine, 0.3f}});
        cache   = SynthSound({{990, 990, 0.06f, Shape::Sine, 0.35f}, {1480, 1480, 0.12f, Shape::Sine, 0.35f}});
        emp     = SynthSound({{0, 0, 0.06f, Shape::Noise, 0.25f}, {1400, 90, 0.45f, Shape::Sine, 0.45f}});
        decoy   = SynthSound({{500, 700, 0.06f, Shape::Triangle, 0.35f}, {500, 700, 0.06f, Shape::Triangle, 0.35f},
                              {500, 900, 0.1f, Shape::Triangle, 0.35f}});
        spotted = SynthSound({{880, 880, 0.08f, Shape::Square, 0.12f}, {660, 660, 0.08f, Shape::Square, 0.12f},
                              {880, 880, 0.12f, Shape::Square, 0.12f}});
        caught  = SynthSound({{440, 60, 0.6f, Shape::Square, 0.16f}});
        win     = SynthSound({{523, 523, 0.1f, Shape::Triangle, 0.4f}, {659, 659, 0.1f, Shape::Triangle, 0.4f},
                              {784, 784, 0.1f, Shape::Triangle, 0.4f}, {1047, 1047, 0.35f, Shape::Triangle, 0.4f}});
        click   = SynthSound({{1000, 1200, 0.035f, Shape::Sine, 0.25f}});
    }

    void play(const Sound& s) const {
        if (ready && !muted) PlaySound(s);
    }

    void unload() {
        if (!ready) return;
        for (Sound* s : {&move, &invalid, &key, &unlock, &cache, &emp, &decoy, &spotted, &caught, &win, &click}) {
            UnloadSound(*s);
        }
    }
};
