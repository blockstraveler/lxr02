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
    return layout;
}

DrumSynthProcessor::DrumSynthProcessor()
    : AudioProcessor (BusesProperties()
                          .withOutput ("Main", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Out 2", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    for (const auto& p : kParams)
        paramValues.push_back (apvts.getRawParameterValue (paramId (p)));
    sentValues.assign (paramValues.size(), -1);
    for (int v = 0; v < numFaders; ++v)
        levelValues[(size_t) v] = apvts.getRawParameterValue (levelId (v));
    masterValue = apvts.getRawParameterValue ("master");
    noteMapValue = apvts.getRawParameterValue ("note_map");
}

bool DrumSynthProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    if (layouts.outputBuses.size() > 1)
    {
        const auto& aux = layouts.outputBuses[1];
        if (! aux.isDisabled() && aux != juce::AudioChannelSet::stereo())
            return false;
    }
    return layouts.inputBuses.isEmpty();
}

void DrumSynthProcessor::prepareToPlay (double sampleRate, int)
{
    EngineHost::Scope scope (engine);
    engine.prepare (sampleRate);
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

    auto mainBus = getBusBuffer (buffer, false, 0);
    const bool out2Active = getBusCount (false) > 1 && getBus (false, 1)->isEnabled()
                            && getBus (false, 1)->getNumberOfChannels() == 2;

    float* mainL = mainBus.getWritePointer (0);
    float* mainR = mainBus.getNumChannels() > 1 ? mainBus.getWritePointer (1) : nullptr;
    float* o2L = nullptr;
    float* o2R = nullptr;
    if (out2Active)
    {
        auto aux = getBusBuffer (buffer, false, 1);
        o2L = aux.getWritePointer (0);
        o2R = aux.getWritePointer (1);
    }

    EngineHost::Scope scope (engine);

    engine.setOut2Connected (out2Active);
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
            engine.render (mainL + pos, mainR ? mainR + pos : nullptr,
                           o2L ? o2L + pos : nullptr, o2R ? o2R + pos : nullptr, at - pos);
            pos = at;
        }
        handleMidi (meta.getMessage());
    }
    if (pos < numSamples)
        engine.render (mainL + pos, mainR ? mainR + pos : nullptr,
                       o2L ? o2L + pos : nullptr, o2R ? o2R + pos : nullptr, numSamples - pos);

    const float master = masterValue->load();
    buffer.applyGain (master * master);
    midi.clear();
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
