// SPDX-License-Identifier: GPL-3.0-only
//
// EngineHost - one plugin instance's view of the ported firmware engine.
//
// The firmware is written around global variables. All instances in a process
// share that code, so each instance owns a private copy of the engine's
// mutable state (see engine/shim/host_sections.h) which is swapped in while
// that instance renders. Engine access is serialised by a process-wide lock.
#pragma once

#include <cstdint>
#include <mutex>
#include <vector>
#include <juce_audio_basics/juce_audio_basics.h>

class EngineHost
{
public:
    static constexpr double engineRate = 44140.0; // the firmware's real sample rate
    static constexpr int engineBlock = 64;
    static constexpr int numVoiceOuts = 6;                       // drum 1-3, snare, cymbal, hi-hat
    static constexpr int numChannels = 4 + 2 * numVoiceOuts;     // main L/R, out 2 L/R, voice L/R...

    EngineHost();
    ~EngineHost();

    // Holds the engine for this instance for the lifetime of the object.
    class Scope
    {
    public:
        explicit Scope (EngineHost& h);
        ~Scope() = default;
    private:
        std::unique_lock<std::mutex> lock;
    };

    // --- everything below must be called inside a Scope ---
    void prepare (double hostSampleRate);
    void reset();
    void setParam (int engineIndex, uint8_t value);
    void noteOn (int voice, int note, int velocity);
    void setVoiceLevel (int voice, float level);
    void setOut2Connected (bool connected);
    /** 1 (off), 2 or 4: voice oversampling inside the engine. Cheap to call every block. */
    void setOversampling (int factor);
    /** Analog drift / per-hit variance, 0..1 each (0 = untouched firmware sound). */
    void setAnalog (float character, float variance);
    void seedAnalog (uint32_t seed);
    void setVoiceOutputEnabled (int voice, bool enabled);

    // Render numSamples at the host rate. outs has numChannels entries in the
    // order main L/R, out 2 L/R, voice 1 L/R ... voice 6 L/R; any may be null.
    void render (float* const* outs, int numSamples);

    int getLatencySamples() const;

private:
    void pullEngineBlock();
    void makeCurrent();

    std::vector<unsigned char> state;
    double ratio = 1.0;                       // engine samples per host sample
    std::vector<float> fifo[numChannels];
    size_t fifoRead = 0;
    juce::WindowedSincInterpolator interp[numChannels];

    static std::mutex& engineMutex();
    static EngineHost*& owner();
    static const std::vector<unsigned char>& pristineState();
};
