// SPDX-License-Identifier: GPL-3.0-only
#include "PluginEditor.h"

namespace
{
    const juce::Colour bg       { 0xff15181d };
    const juce::Colour card     { 0xff1f242b };
    const juce::Colour cardEdge { 0xff2c333c };
    const juce::Colour textDim  { 0xff8b95a1 };
    const juce::Colour textHi   { 0xffe8ecf0 };

    const juce::Colour voiceColours[] = {
        juce::Colour (0xffe8a33d), juce::Colour (0xffe07a3f), juce::Colour (0xffd65a5a),
        juce::Colour (0xff5fb3a8), juce::Colour (0xff6e9ee0), juce::Colour (0xffa685e0),
        juce::Colour (0xffc785c0), juce::Colour (0xff9aa5b1) };

    const char* const sectionOrder[] = { "Osc", "FM", "Amp EG", "Mod EG", "Click", "Filter",
                                         "LFO", "Velocity", "Mix", "FX", "Global" };
    const char* const sectionTitles[] = { "Oscillator", "FM / modulators", "Amp envelope", "Pitch envelope",
                                          "Click (transient)", "Filter", "LFO", "Velocity", "Mixer",
                                          "Effect", "Global" };

    juce::String shortLabel (const ParamInfo& p)
    {
        // strip the "Drum 1 " / "FX " / section prefix: the tab and panel already say it
        juce::String n (p.name), g (p.group);
        if (n.startsWith (g + " ")) n = n.substring (g.length() + 1);
        for (auto pre : { "Amp ", "Pitch EG ", "Filter ", "Click ", "LFO ", "Vel ", "FM ", "FX " })
            if (n.startsWith (pre) && n.length() > (int) strlen (pre) + 2) { n = n.substring ((int) strlen (pre)); break; }
        return n;
    }
}

//==============================================================================
DrumSynthLookAndFeel::DrumSynthLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, bg);
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff171b20));
    setColour (juce::ComboBox::outlineColourId, cardEdge);
    setColour (juce::ComboBox::textColourId, textHi);
    setColour (juce::ComboBox::arrowColourId, textDim);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1b2026));
    setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff2e3640));
    setColour (juce::TextButton::buttonColourId, juce::Colour (0xff222830));
    setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff343d48));
    setColour (juce::TextButton::textColourOffId, textDim);
    setColour (juce::TextButton::textColourOnId, textHi);
    setColour (juce::Slider::textBoxTextColourId, textHi);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::ToggleButton::textColourId, textHi);
    setColour (juce::ToggleButton::tickColourId, accent);
    setColour (juce::ToggleButton::tickDisabledColourId, textDim);
    setColour (juce::ScrollBar::thumbColourId, cardEdge);
}

void DrumSynthLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                             float start, float end, juce::Slider& s)
{
    const auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (3.f);
    const float r = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const float angle = start + pos * (end - start);
    const auto col = s.findColour (juce::Slider::rotarySliderFillColourId);

    juce::Path track;
    track.addCentredArc (c.x, c.y, r - 2.f, r - 2.f, 0.f, start, end, true);
    g.setColour (cardEdge);
    g.strokePath (track, juce::PathStrokeType (3.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // bipolar knobs fill from the centre
    const bool bipolar = s.getProperties().getWithDefault ("bipolar", false);
    const float from = bipolar ? (start + end) * 0.5f : start;
    juce::Path val;
    val.addCentredArc (c.x, c.y, r - 2.f, r - 2.f, 0.f, juce::jmin (from, angle), juce::jmax (from, angle), true);
    g.setColour (col);
    g.strokePath (val, juce::PathStrokeType (3.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour (juce::Colour (0xff2a3038));
    g.fillEllipse (juce::Rectangle<float> (r * 1.3f, r * 1.3f).withCentre (c));
    juce::Path tick;
    tick.addRoundedRectangle (-1.2f, -r * 0.62f, 2.4f, r * 0.38f, 1.f);
    g.setColour (textHi);
    g.fillPath (tick, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
}

void DrumSynthLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float,
                                             float, juce::Slider::SliderStyle, juce::Slider& s)
{
    const auto b = juce::Rectangle<int> (x, y, w, h).toFloat();
    const auto rail = juce::Rectangle<float> (4.f, b.getHeight()).withCentre (b.getCentre());
    g.setColour (cardEdge);
    g.fillRoundedRectangle (rail, 2.f);
    g.setColour (s.findColour (juce::Slider::trackColourId));
    g.fillRoundedRectangle (rail.withTop (pos), 2.f);
    const auto thumb = juce::Rectangle<float> (b.getWidth() * 0.8f, 10.f).withCentre ({ b.getCentreX(), pos });
    g.setColour (juce::Colour (0xffcfd6dd));
    g.fillRoundedRectangle (thumb, 2.f);
}

//==============================================================================
ParamControl::ParamControl (juce::AudioProcessorValueTreeState& apvts, const ParamInfo& p)
    : label (shortLabel (p))
{
    const auto id = DrumSynthProcessor::paramId (p);
    switch (p.kind)
    {
        case ParamKind::Choice:
        {
            combo = std::make_unique<juce::ComboBox>();
            if (auto* param = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter (id)))
                combo->addItemList (param->choices, 1);
            addAndMakeVisible (*combo);
            comboAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, id, *combo);
            break;
        }
        case ParamKind::Bool:
            toggle = std::make_unique<juce::ToggleButton>();
            addAndMakeVisible (*toggle);
            toggleAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, id, *toggle);
            break;
        case ParamKind::Int:
        case ParamKind::Bipolar:
            slider = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
            slider->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 56, 16);
            slider->getProperties().set ("bipolar", p.kind == ParamKind::Bipolar);
            addAndMakeVisible (*slider);
            sliderAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, id, *slider);
            break;
    }

}

void ParamControl::paint (juce::Graphics& g)
{
    g.setColour (textDim);
    g.setFont (12.f);
    g.drawFittedText (label, getLocalBounds().removeFromTop (16), juce::Justification::centred, 1);
}

void ParamControl::resized()
{
    auto b = getLocalBounds();
    b.removeFromTop (16);
    if (slider) slider->setBounds (b);
    if (combo) combo->setBounds (b.withSizeKeepingCentre (b.getWidth() - 6, 24));
    if (toggle) toggle->setBounds (b.withSizeKeepingCentre (24, 24));
}

//==============================================================================
SectionPanel::SectionPanel (const juce::String& t, juce::Colour a) : title (t), accent (a) {}

void SectionPanel::add (std::unique_ptr<ParamControl> c)
{
    addAndMakeVisible (*c);
    controls.push_back (std::move (c));
}

void SectionPanel::layout (int width, bool apply, int& heightOut) const
{
    constexpr int pad = 10, titleH = 24, knobW = 74, comboW = 130, rowH = 82;
    int x = pad, y = titleH + 4;
    for (auto& c : controls)
    {
        const int w = c->isWide() ? comboW : knobW;
        if (x + w > width - pad && x > pad) { x = pad; y += rowH; }
        if (apply) c->setBounds (x, y, w, c->isWide() ? 44 : rowH - 4);
        x += w + 6;
    }
    heightOut = y + rowH + 2;
}

int SectionPanel::preferredHeight (int width) const
{
    int h = 0;
    layout (width, false, h);
    return h;
}

void SectionPanel::resized()
{
    int h = 0;
    layout (getWidth(), true, h);
}

void SectionPanel::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (1.f);
    g.setColour (card);
    g.fillRoundedRectangle (b, 8.f);
    g.setColour (cardEdge);
    g.drawRoundedRectangle (b, 8.f, 1.f);
    g.setColour (accent);
    g.fillRoundedRectangle (juce::Rectangle<float> (10.f, 9.f, 3.f, 12.f), 1.5f);
    g.setColour (textHi);
    g.setFont (juce::Font (juce::FontOptions (14.f, juce::Font::bold)));
    g.drawText (title, 20, 4, getWidth() - 30, 22, juce::Justification::centredLeft);
}

//==============================================================================
TriggerPad::TriggerPad (const juce::String& n, juce::Colour c, std::function<void()> f)
    : name (n), colour (c), onHit (std::move (f)) {}

void TriggerPad::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (2.f);
    g.setColour (juce::Colour (0xff20262d).interpolatedWith (colour, 0.15f + 0.6f * glow));
    g.fillRoundedRectangle (b, 6.f);
    g.setColour (colour.withAlpha (0.5f + 0.5f * glow));
    g.drawRoundedRectangle (b, 6.f, 1.5f);
    g.setColour (textHi);
    g.setFont (12.f);
    g.drawFittedText (name, getLocalBounds().reduced (4), juce::Justification::centred, 2);
}

void TriggerPad::mouseDown (const juce::MouseEvent&) { if (onHit) onHit(); }

void TriggerPad::decay()
{
    if (glow > 0.f) { glow = juce::jmax (0.f, glow - 0.12f); repaint(); }
}

//==============================================================================
DrumSynthEditor::DrumSynthEditor (DrumSynthProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);

    groups = { "Drum 1", "Drum 2", "Drum 3", "Snare", "Cymbal", "Hi-hat", "FX" };
    for (int i = 0; i < groups.size(); ++i)
    {
        groupColours.push_back (voiceColours[i]);
        auto* t = tabs.add (new juce::TextButton (groups[i]));
        t->setClickingTogglesState (true);
        t->setRadioGroupId (1);
        t->onClick = [this, i] { showGroup (i); };
        addAndMakeVisible (t);
    }

    viewport.setViewedComponent (&panelHolder, false);
    viewport.setScrollBarsShown (true, false);
    addAndMakeVisible (viewport);

    for (int v = 0; v < DrumSynthProcessor::numVoices; ++v)
    {
        auto* pad = pads.add (new TriggerPad (DrumSynthProcessor::voiceNames[v], voiceColours[juce::jmin (v, 6)],
                                              [this, v] { proc.triggerFromUI (v); }));
        addAndMakeVisible (pad);
    }
    for (int v = 0; v < DrumSynthProcessor::numFaders; ++v)
    {
        auto* f = faders.add (new juce::Slider (juce::Slider::LinearVertical, juce::Slider::NoTextBox));
        f->setColour (juce::Slider::trackColourId, voiceColours[v]);
        f->setTooltip (juce::String (DrumSynthProcessor::faderNames[v]) + " level");
        addAndMakeVisible (f);
        faderAtts.add (new juce::AudioProcessorValueTreeState::SliderAttachment (proc.apvts, DrumSynthProcessor::levelId (v), *f));
    }
    master.setSliderStyle (juce::Slider::LinearVertical);
    master.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    master.setColour (juce::Slider::trackColourId, juce::Colour (0xffcfd6dd));
    addAndMakeVisible (master);
    masterAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "master", master);

    if (auto* nm = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter ("note_map")))
        noteMap.addItemList (nm->choices, 1);
    addAndMakeVisible (noteMap);
    noteMapAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "note_map", noteMap);

    initButton.onClick = [this]
    {
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Init kit",
            "Reset every sound parameter to the init kit?", "Reset", "Cancel", this,
            juce::ModalCallbackFunction::create ([this] (int r) { if (r == 1) proc.resetToInitKit(); }));
    };
    addAndMakeVisible (initButton);

    aboutButton.onClick = [this]
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, JucePlugin_Name,
            juce::String (JucePlugin_Name) + " " JucePlugin_VersionString "\n\n"
            "A drum synthesizer plugin built on the open-source (GPLv3) sound engine of the "
            "Erica Synths LXR-02 firmware. This is an independent, modified version; it is not "
            "made, endorsed or supported by Erica Synths.\n\n"
            "Licensed under the GNU GPL version 3. Source code: see the project repository.\n\n"
            "MIDI: GM drum keys on channel 1 (or C1 upward), or channels 2-8 to play voices 1-7 "
            "chromatically.", "OK", this);
    };
    addAndMakeVisible (aboutButton);

    setSize (1040, 680);
    tabs[0]->setToggleState (true, juce::dontSendNotification);
    showGroup (0);
    startTimerHz (30);
}

DrumSynthEditor::~DrumSynthEditor()
{
    setLookAndFeel (nullptr);
}

void DrumSynthEditor::showGroup (int index)
{
    currentGroup = index;
    panels.clear();
    const auto accent = groupColours[(size_t) index];
    lnf.setColour (juce::Slider::rotarySliderFillColourId, accent);
    const juce::String group = groups[index];

    for (size_t s = 0; s < std::size (sectionOrder); ++s)
    {
        std::unique_ptr<SectionPanel> panel;
        for (const auto& p : paramtable::kParams)
        {
            const bool inGroup = group == "FX" ? (juce::String (p.group) == "FX" || juce::String (p.group) == "Global")
                                               : juce::String (p.group) == group;
            if (! inGroup || juce::String (p.section) != sectionOrder[s])
                continue;
            if (! panel)
                panel = std::make_unique<SectionPanel> (sectionTitles[s], accent);
            panel->add (std::make_unique<ParamControl> (proc.apvts, p));
        }
        if (panel)
        {
            panelHolder.addAndMakeVisible (*panel);
            panels.add (panel.release());
        }
    }
    layoutPanels();
    repaint();
}

void DrumSynthEditor::layoutPanels()
{
    const int width = viewport.getWidth() - viewport.getScrollBarThickness() - 4;
    if (width <= 0) return;
    // two columns of panels, each placed in the shorter column
    const int colW = (width - 10) / 2;
    int colY[2] = { 0, 0 };
    for (auto* p : panels)
    {
        const int col = colY[0] <= colY[1] ? 0 : 1;
        const int h = p->preferredHeight (colW);
        p->setBounds (col * (colW + 10), colY[col], colW, h);
        colY[col] += h + 10;
    }
    panelHolder.setSize (width, juce::jmax (colY[0], colY[1]));
}

void DrumSynthEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    auto header = getLocalBounds().removeFromTop (52).toFloat();
    g.setColour (juce::Colour (0xff1b1f25));
    g.fillRect (header);
    g.setColour (textHi);
    g.setFont (juce::Font (juce::FontOptions (24.f, juce::Font::bold)));
    g.drawText (juce::String (JucePlugin_Name).toUpperCase(), 18, 0, 300, 52, juce::Justification::centredLeft);
    g.setColour (textDim);
    g.setFont (12.f);
    g.drawText ("six-voice drum synthesizer", 18 + 170, 0, 300, 52, juce::Justification::centredLeft);

    auto right = getLocalBounds().removeFromRight (250).withTrimmedTop (52);
    g.setColour (juce::Colour (0xff1a1e24));
    g.fillRect (right);
    g.setColour (textDim);
    g.drawText ("TRIGGER", right.getX() + 14, right.getY() + 8, 200, 16, juce::Justification::centredLeft);
    g.drawText ("LEVELS", right.getX() + 14, right.getY() + 300, 200, 16, juce::Justification::centredLeft);
    for (int v = 0; v < faders.size(); ++v)
    {
        auto fb = faders[v]->getBounds();
        static const char* const shortFader[] = { "D1", "D2", "D3", "SD", "CY", "HH" };
        g.drawFittedText (shortFader[v],
                          fb.getX() - 4, fb.getBottom() + 2, fb.getWidth() + 8, 14, juce::Justification::centred, 1);
    }
    auto mb = master.getBounds();
    g.drawText ("Main", mb.getX() - 4, mb.getBottom() + 2, mb.getWidth() + 8, 14, juce::Justification::centred);
}

void DrumSynthEditor::resized()
{
    auto b = getLocalBounds();
    auto header = b.removeFromTop (52);
    aboutButton.setBounds (header.removeFromRight (80).reduced (10, 13));
    initButton.setBounds (header.removeFromRight (90).reduced (6, 13));
    noteMap.setBounds (header.removeFromRight (150).reduced (6, 13));

    auto right = b.removeFromRight (250);
    auto padArea = right.withTrimmedTop (28).removeFromTop (262).reduced (12, 0);
    const int padH = (padArea.getHeight() - 3 * 6) / 4;
    for (int i = 0; i < pads.size(); ++i)
    {
        const int col = i % 2, row = i / 2;
        const int w = (padArea.getWidth() - 6) / 2;
        pads[i]->setBounds (padArea.getX() + col * (w + 6), padArea.getY() + row * (padH + 6), w, padH);
    }
    auto faderArea = right.withTrimmedTop (322).withTrimmedBottom (24).reduced (12, 0);
    const int n = faders.size() + 1;
    const int fw = faderArea.getWidth() / n;
    for (int i = 0; i < faders.size(); ++i)
        faders[i]->setBounds (faderArea.getX() + i * fw + 4, faderArea.getY(), fw - 8, faderArea.getHeight());
    master.setBounds (faderArea.getX() + faders.size() * fw + 4, faderArea.getY(), fw - 8, faderArea.getHeight());

    auto tabRow = b.removeFromTop (44).reduced (12, 8);
    const int tw = tabRow.getWidth() / tabs.size();
    for (int i = 0; i < tabs.size(); ++i)
        tabs[i]->setBounds (tabRow.getX() + i * tw, tabRow.getY(), tw - 4, tabRow.getHeight());

    viewport.setBounds (b.reduced (12, 4));
    layoutPanels();
}

void DrumSynthEditor::timerCallback()
{
    for (int v = 0; v < pads.size(); ++v)
    {
        if (proc.consumeActivity (v))
            pads[v]->flash();
        else
            pads[v]->decay();
    }
}
