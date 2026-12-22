// SPDX-License-Identifier: GPL-3.0-only
#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace paramtable;

const char* const DrumSynthProcessor::voiceNames[numVoices] =
    { "Drum 1", "Drum 2", "Drum 3", "Snare", "Cymbal", "Closed hat", "Open hat" };
const char* const DrumSynthProcessor::faderNames[numFaders] =
    { "Drum 1", "Drum 2", "Drum 3", "Snare", "Cymbal", "Hi-hat" };

namespace
{
    constexpr int kPitchNeutralNote = 60;   // SEQ_DEFAULT_NOTE in the firmware

    // General-MIDI style percussion keys -> engine voice
    int gmVoiceForNote (int note)
    {
        switch (note)
        {
            case 35: case 36:                     return 0; // kick
            case 41: case 43: case 45: case 47:   return 1; // low/mid tom
            case 48: case 50:                     return 2; // high tom
            case 37: case 38: case 40:            return 3; // snare, rim
            case 39: case 49: case 51: case 52:
            case 55: case 57: case 59:            return 4; // clap / cymbals
            case 42: case 44:                     return 5; // closed / pedal hat
            case 46:                              return 6; // open hat
            default:                              return -1;
        }
    }

    juce::String bipolarText (int v) { return v > 0 ? "+" + juce::String (v) : juce::String (v); }
}

juce::AudioProcessorValueTreeState::ParameterLayout DrumSynthProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const int version = 1;

    for (const auto& p : kParams)
    {
        const juce::ParameterID pid { paramId (p), version };
        const juce::String name (p.name);
        switch (p.kind)
        {
            case ParamKind::Choice:
            {
                juce::StringArray items;
                for (int v = p.minValue; v <= p.maxValue; ++v)
                    items.add (p.choices[v]);
                layout.add (std::make_unique<juce::AudioParameterChoice> (pid, name, items, p.defaultValue - p.minValue));
                break;
            }
            case ParamKind::Bool:
                layout.add (std::make_unique<juce::AudioParameterBool> (pid, name, p.defaultValue != 0));
                break;
            case ParamKind::Bipolar:
            {
                const int off = p.displayOffset;
                layout.add (std::make_unique<juce::AudioParameterInt> (pid, name, p.minValue, p.maxValue, p.defaultValue,
                    juce::AudioParameterIntAttributes()
                        .withStringFromValueFunction ([off] (int v, int) { return bipolarText (v - off); })
                        .withValueFromStringFunction ([off] (const juce::String& s) { return s.getIntValue() + off; })));
                break;
            }
            case ParamKind::Int:
                layout.add (std::make_unique<juce::AudioParameterInt> (pid, name, p.minValue, p.maxValue, p.defaultValue));
                break;
        }
    }

    for (int v = 0; v < numFaders; ++v)
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { levelId (v), version },
            juce::String (faderNames[v]) + " Level", juce::NormalisableRange<float> (0.f, 1.f), 1.f));

    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "master", version }, "Master",
        juce::NormalisableRange<float> (0.f, 1.f), 1.f));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "note_map", version }, "Note map",
        juce::StringArray { "GM drum keys", "C1 upward" }, 0));
    // Runs the voices' per-sample DSP at 2x/4x the firmware rate to reduce aliasing.
    // Off is bit-identical to the firmware sound.
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "oversampling", version }, "Oversampling",
        juce::StringArray { "Off", "2x", "4x" }, 0));
    // Analog behaviour. Both 0 by default, where the sound is exactly the firmware's.
    auto percent = juce::AudioParameterFloatAttributes().withStringFromValueFunction (
        [] (float v, int) { return juce::String (juce::roundToInt (v * 100.f)) + " %"; });
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "character", version }, "Character",
        juce::NormalisableRange<float> (0.f, 1.f), 0.f, percent));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "variance", version }, "Variance",
        juce::NormalisableRange<float> (0.f, 1.f), 0.f, percent));
    return layout;
}

DrumSynthProcessor::DrumSynthProcessor()
    : AudioProcessor (BusesProperties()
                          .withOutput ("Main", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Out 2", juce::AudioChannelSet::stereo(), false)
                          .withOutput ("Drum 1", juce::AudioChannelSet::stereo(), false)
                          .withOutput ("Drum 2", juce::AudioChannelSet::stereo(), false)
                          .withOutput ("Drum 3", juce::AudioChannelSet::stereo(), false)
                          .withOutput ("Snare", juce::AudioChannelSet::stereo(), false)
                          .withOutput ("Cymbal", juce::AudioChannelSet::stereo(), false)
                          .withOutput ("Hi-hat", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    for (const auto& p : kParams)
        paramValues.push_back (apvts.getRawParameterValue (paramId (p)));
    sentValues.assign (paramValues.size(), -1);
    for (int v = 0; v < numFaders; ++v)
        levelValues[(size_t) v] = apvts.getRawParameterValue (levelId (v));
    masterValue = apvts.getRawParameterValue ("master");
    noteMapValue = apvts.getRawParameterValue ("note_map");
    oversamplingValue = apvts.getRawParameterValue ("oversampling");
    characterValue = apvts.getRawParameterValue ("character");
    varianceValue = apvts.getRawParameterValue ("variance");
}

bool DrumSynthProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    for (int i = 1; i < layouts.outputBuses.size(); ++i)
    {
        const auto& aux = layouts.outputBuses.getReference (i);
        if (! aux.isDisabled() && aux != juce::AudioChannelSet::stereo())
            return false;
    }
    return layouts.inputBuses.isEmpty();
}

void DrumSynthProcessor::prepareToPlay (double sampleRate, int)
{
    EngineHost::Scope scope (engine);
    engine.prepare (sampleRate);
    // every instance drifts and varies differently
    engine.seedAnalog ((uint32_t) juce::Random::getSystemRandom().nextInt() | 1u);
    dcCoef = (float) (1.0 - juce::MathConstants<double>::twoPi * 5.0 / sampleRate);
    dcX.fill (0.f); dcY.fill (0.f);
    lastCharacter = characterValue->load();
    setLatencySamples (0); // a drum machine: keep hits early rather than delay the whole track
}

int DrumSynthProcessor::engineValueOf (size_t i) const
{
    const auto& p = kParams[i];
    const float raw = paramValues[i]->load (std::memory_order_relaxed);
    switch (p.kind)
    {
        case ParamKind::Choice: return p.minValue + juce::roundToInt (raw);
        case ParamKind::Bool:   return raw >= 0.5f ? 1 : 0;
        case ParamKind::Int:
        case ParamKind::Bipolar: break;
    }
    return juce::jlimit (p.minValue, p.maxValue, juce::roundToInt (raw));
}

void DrumSynthProcessor::trigger (int voice, int note, int velocity)
{
    if (voice < 0 || voice >= numVoices || velocity <= 0)
        return;
    engine.noteOn (voice, note, velocity);
    activity.fetch_or (1u << voice);
}

void DrumSynthProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (! m.isNoteOn())
        return;
    const int ch = m.getChannel();
    const int note = m.getNoteNumber();
    const int vel = m.getVelocity();

    // Channels 2-8 play voices 1-7 chromatically (the key sets the pitch),
    // like the per-voice MIDI channels of the hardware.
    if (ch >= 2 && ch <= 8)
    {
        trigger (ch - 2, note, vel);
        return;
    }

    const int voice = noteMapValue->load() < 0.5f ? gmVoiceForNote (note)
                                                  : (note >= 36 && note < 36 + numVoices ? note - 36 : -1);
    trigger (voice, kPitchNeutralNote, vel);
}

void DrumSynthProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();

    // Bus 0 main, 1 out 2, 2-7 one per engine voice ("multichannel out").
    std::array<float*, EngineHost::numChannels> outs {};
    std::array<bool, 2 + EngineHost::numVoiceOuts> busActive {};
    for (int b = 0; b < juce::jmin (getBusCount (false), (int) busActive.size()); ++b)
    {
        auto* bus = getBus (false, b);
        if (bus == nullptr || ! bus->isEnabled() || bus->getNumberOfChannels() != 2)
            continue;
        auto bb = getBusBuffer (buffer, false, b);
        outs[(size_t) (2 * b)] = bb.getWritePointer (0);
        outs[(size_t) (2 * b + 1)] = bb.getWritePointer (1);
        busActive[(size_t) b] = true;
    }
    const bool out2Active = busActive[1];

    EngineHost::Scope scope (engine);

    engine.setOut2Connected (out2Active);
    {
        const int osIndex = juce::roundToInt (oversamplingValue->load());
        engine.setOversampling (osIndex >= 2 ? 4 : osIndex == 1 ? 2 : 1);
    }
    const float character = characterValue->load();
    engine.setAnalog (character, varianceValue->load());
    for (int v = 0; v < EngineHost::numVoiceOuts; ++v)
        engine.setVoiceOutputEnabled (v, busActive[(size_t) (2 + v)]);
    for (size_t i = 0; i < paramValues.size(); ++i)
    {
        const int v = engineValueOf (i);
        if (v != sentValues[i])
        {
            engine.setParam (kParams[i].engineIndex, (uint8_t) v);
            sentValues[i] = v;
        }
    }
    // The hardware's per-voice faders (the two hi-hats share one).
    for (int v = 0; v < numFaders; ++v)
    {
        const float level = levelValues[(size_t) v]->load();
        engine.setVoiceLevel (v, level * level);
    }

    if (const auto ui = pendingUITriggers.exchange (0))
        for (int v = 0; v < numVoices; ++v)
            if (ui & (1u << v))
                trigger (v, kPitchNeutralNote, 100);

    int pos = 0;
    for (const auto meta : midi)
    {
        const int at = juce::jlimit (0, numSamples, meta.samplePosition);
        if (at > pos)
        {
            renderRange (outs, pos, at - pos);
            pos = at;
        }
        handleMidi (meta.getMessage());
    }
    if (pos < numSamples)
        renderRange (outs, pos, numSamples - pos);

    const float master = masterValue->load();
    buffer.applyGain (master * master);
    applyOutputCharacter (outs, numSamples, character);
    midi.clear();
}

// "Character" output stage: a gentle, slightly asymmetric soft saturation
// (unity gain for small signals, adds mostly 2nd/3rd harmonics as levels rise)
// followed by a 5 Hz DC blocker. Bypassed completely at 0.
void DrumSynthProcessor::applyOutputCharacter (const std::array<float*, EngineHost::numChannels>& outs,
                                               int numSamples, float character)
{
    const float from = lastCharacter;
    lastCharacter = character;
    if (from <= 0.f && character <= 0.f)
        return;
    for (size_t c = 0; c < outs.size(); ++c)
    {
        float* x = outs[c];
        if (x == nullptr)
            continue;
        float xm = dcX[c], ym = dcY[c];
        for (int i = 0; i < numSamples; ++i)
        {
            const float amt = from + (character - from) * (float) (i + 1) / (float) numSamples;
            const float d = 1.f + 1.5f * amt, bias = 0.12f * amt;
            const float tb = std::tanh (d * bias);
            const float norm = 1.f / (d * (1.f - tb * tb));                 // slope 1 at x = 0
            const float sat = (std::tanh (d * (x[i] + bias)) - tb) * norm;
            const float in = x[i] + amt * (sat - x[i]);
            const float y = in - xm + dcCoef * ym;                          // DC blocker
            xm = in; ym = y;
            x[i] = amt > 0.f ? y : in;
        }
        dcX[c] = xm; dcY[c] = ym;
    }
}

void DrumSynthProcessor::renderRange (const std::array<float*, EngineHost::numChannels>& outs, int start, int n)
{
    std::array<float*, EngineHost::numChannels> o {};
    for (size_t c = 0; c < o.size(); ++c)
        o[c] = outs[c] != nullptr ? outs[c] + start : nullptr;
    engine.render (o.data(), n);
}

void DrumSynthProcessor::resetToInitKit()
{
    for (auto* p : apvts.processor.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            rp->setValueNotifyingHost (rp->getDefaultValue());
}

void DrumSynthProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("format", 1, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void DrumSynthProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* DrumSynthProcessor::createEditor() { return new DrumSynthEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DrumSynthProcessor(); }
