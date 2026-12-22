// SPDX-License-Identifier: GPL-3.0-only
#include "EngineHost.h"
#include "host_engine.h"
#include "host_state.h"

std::mutex& EngineHost::engineMutex() { static std::mutex m; return m; }
EngineHost*& EngineHost::owner() { static EngineHost* o = nullptr; return o; }

// Snapshot of the engine's globals before any instance touched them. Must be
// taken under the lock before the first host_engine_init() in the process.
const std::vector<unsigned char>& EngineHost::pristineState()
{
    static const std::vector<unsigned char> s = []
    {
        std::vector<unsigned char> v (host_state_size());
        host_state_save (v.data());
        return v;
    }();
    return s;
}

EngineHost::EngineHost()
{
    std::lock_guard<std::mutex> l (engineMutex());
    const auto& pristine = pristineState();
    jassert (pristine.size() > 100000); // engine state sections were not found

    if (auto* o = owner())
        host_state_save (o->state.data());

    state = pristine;
    host_state_load (state.data());
    host_engine_init();
    owner() = this;
}

EngineHost::~EngineHost()
{
    std::lock_guard<std::mutex> l (engineMutex());
    if (owner() == this)
        owner() = nullptr;
}

EngineHost::Scope::Scope (EngineHost& h) : lock (engineMutex())
{
    h.makeCurrent();
}

void EngineHost::makeCurrent()
{
    auto*& o = owner();
    if (o == this)
        return;
    if (o != nullptr)
        host_state_save (o->state.data());
    host_state_load (state.data());
    o = this;
}

void EngineHost::prepare (double hostSampleRate)
{
    ratio = engineRate / hostSampleRate;
    reset();
}

void EngineHost::reset()
{
    for (auto& f : fifo) f.clear();
    fifoRead = 0;
    for (auto& i : interp) i.reset();
}

void EngineHost::setParam (int engineIndex, uint8_t value) { host_engine_setParam ((uint16_t) engineIndex, value); }
void EngineHost::noteOn (int voice, int note, int velocity) { host_engine_noteOn ((uint8_t) voice, (uint8_t) note, (uint8_t) velocity); }
void EngineHost::setVoiceLevel (int voice, float level) { host_engine_setFaderVolume ((uint8_t) voice, level); }
void EngineHost::setOut2Connected (bool c) { host_engine_setOut2Connected (c ? 1 : 0); }
void EngineHost::setOversampling (int factor) { host_engine_setOversampling (factor); }
void EngineHost::setAnalog (float character, float variance) { host_engine_setAnalog (character, variance); }
void EngineHost::seedAnalog (uint32_t seed) { host_engine_seedAnalog (seed); }
void EngineHost::setVoiceOutputEnabled (int v, bool e) { host_setVoiceOutput ((uint8_t) v, e ? 1 : 0); }

int EngineHost::getLatencySamples() const
{
    // windowed-sinc kernel delay plus up to one engine block of buffering
    return (int) std::ceil ((juce::WindowedSincInterpolator::getBaseLatency() + engineBlock) / ratio);
}

void EngineHost::pullEngineBlock()
{
    float b[numChannels][engineBlock];
    host_engine_render (b[0], b[1], b[2], b[3]);
    for (int v = 0; v < numVoiceOuts; ++v)
        host_copyVoiceOutput ((uint8_t) v, b[4 + 2 * v], b[5 + 2 * v]);
    for (int c = 0; c < numChannels; ++c)
        fifo[c].insert (fifo[c].end(), b[c], b[c] + engineBlock);
}

void EngineHost::render (float* const* outs, int numSamples)
{
    float scratch[512];

    int done = 0;
    while (done < numSamples)
    {
        const int n = juce::jmin (numSamples - done, (int) std::size (scratch));
        const size_t needed = (size_t) std::ceil (n * ratio) + 4;
        while (fifo[0].size() - fifoRead < needed)
            pullEngineBlock();

        int used = 0;
        // every channel's interpolator runs, so they stay sample-aligned
        for (int c = 0; c < numChannels; ++c)
        {
            float* dst = outs[c] != nullptr ? outs[c] + done : scratch;
            used = interp[c].process (ratio, fifo[c].data() + fifoRead, dst, n);
        }
        fifoRead += (size_t) used;
        done += n;

        if (fifoRead > 8192)
        {
            for (auto& f : fifo)
                f.erase (f.begin(), f.begin() + (std::ptrdiff_t) fifoRead);
            fifoRead = 0;
        }
    }
}
