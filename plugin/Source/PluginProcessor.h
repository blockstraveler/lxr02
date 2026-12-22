// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <array>
#include <atomic>
#include <juce_audio_processors/juce_audio_processors.h>
#include "EngineHost.h"
#include "ParamTable.h"

class DrumSynthProcessor : public juce::AudioProcessor
{
public:
    static constexpr int numVoices = 7;   // drum 1-3, snare, cymbal, closed hat, open hat
    static constexpr int numFaders = 6;   // one level per engine voice; both hats share one
    static const char* const voiceNames[numVoices];
    static const char* const faderNames[numFaders];

    DrumSynthProcessor();
    ~DrumSynthProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Init"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // UI helpers (message thread)
    void triggerFromUI (int voice) { pendingUITriggers.fetch_or (1u << voice); }
    bool consumeActivity (int voice) { return (activity.fetch_and (~(1u << voice)) >> voice) & 1u; }
    void resetToInitKit();

    juce::AudioProcessorValueTreeState apvts;

    static juce::String paramId (const ParamInfo& p) { return juce::String ("p_") + p.id; }
    static juce::String levelId (int voice) { return "level_" + juce::String (voice + 1); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    int engineValueOf (size_t tableIndex) const;
    void handleMidi (const juce::MidiMessage& m);
    void trigger (int voice, int note, int velocity);
    void renderRange (const std::array<float*, EngineHost::numChannels>& outs, int start, int n);
    void applyOutputCharacter (const std::array<float*, EngineHost::numChannels>& outs, int numSamples, float character);

    EngineHost engine;
    std::vector<std::atomic<float>*> paramValues;   // parallel to paramtable::kParams
    std::vector<int> sentValues;                     // last value sent to the engine
    std::array<std::atomic<float>*, numFaders> levelValues {};
    std::atomic<float>* masterValue = nullptr;
    std::atomic<float>* noteMapValue = nullptr;
    std::atomic<float>* oversamplingValue = nullptr;
    std::atomic<float>* characterValue = nullptr;
    std::atomic<float>* varianceValue = nullptr;
    std::array<float, EngineHost::numChannels> dcX {}, dcY {};
    float dcCoef = 0.9993f, lastCharacter = 0.f;

    std::atomic<uint32_t> pendingUITriggers { 0 };
    std::atomic<uint32_t> activity { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DrumSynthProcessor)
};
