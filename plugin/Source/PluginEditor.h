// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

class DrumSynthLookAndFeel : public juce::LookAndFeel_V4
{
public:
    DrumSynthLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float start, float end, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float min, float max,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    void drawPopupMenuBackground (juce::Graphics&, int, int) override;
    void drawTickBox (juce::Graphics&, juce::Component&, float, float, float, float, bool, bool, bool, bool) override;
    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int, int, int, int, bool, int, int, bool, bool) override;
    int getAlertWindowButtonHeight() override;
};

// One parameter control (knob, menu or switch) with its label.
class ParamControl : public juce::Component
{
public:
    ParamControl (juce::AudioProcessorValueTreeState&, const ParamInfo&);
    void resized() override;
    void paint (juce::Graphics&) override;
    bool isWide() const { return combo != nullptr; }

private:
    juce::String label;
    std::unique_ptr<juce::Slider> slider;
    std::unique_ptr<juce::ComboBox> combo;
    std::unique_ptr<juce::ToggleButton> toggle;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> toggleAtt;
};

// A titled group of controls ("Filter", "LFO", ...).
class SectionPanel : public juce::Component
{
public:
    SectionPanel (const juce::String& title, juce::Colour accent);
    void add (std::unique_ptr<ParamControl> c);
    int preferredHeight (int width) const;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void layout (int width, bool apply, int& heightOut) const;
    juce::String title;
    juce::Colour accent;
    std::vector<std::unique_ptr<ParamControl>> controls;
};

class TriggerPad : public juce::Component
{
public:
    TriggerPad (const juce::String& name, juce::Colour c, std::function<void()> onHit);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void flash() { glow = 1.f; repaint(); }
    void decay();

private:
    juce::String name;
    juce::Colour colour;
    std::function<void()> onHit;
    float glow = 0.f;
};

class DrumSynthEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit DrumSynthEditor (DrumSynthProcessor&);
    ~DrumSynthEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void showGroup (int index);
    void layoutPanels();

    DrumSynthProcessor& proc;
    DrumSynthLookAndFeel lnf;

    juce::StringArray groups;
    std::vector<juce::Colour> groupColours;
    juce::OwnedArray<juce::TextButton> tabs;
    juce::Viewport viewport;
    juce::Component panelHolder;
    juce::OwnedArray<SectionPanel> panels;
    int currentGroup = 0;

    juce::OwnedArray<TriggerPad> pads;
    juce::OwnedArray<juce::Slider> faders;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> faderAtts;
    juce::Slider master;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> masterAtt;
    juce::ComboBox noteMap;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> noteMapAtt;
    juce::Label oversamplingLabel { {}, "OVERSAMPLING" };
    juce::ComboBox oversampling;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> oversamplingAtt;
    juce::Label characterLabel { {}, "CHARACTER" }, varianceLabel { {}, "VARIANCE" };
    juce::Slider character, variance;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> characterAtt, varianceAtt;
    juce::TextButton initButton { "Init kit" };
    juce::TextButton aboutButton { "About" };
    juce::TooltipWindow tooltipWindow { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DrumSynthEditor)
};
