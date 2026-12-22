// SPDX-License-Identifier: GPL-3.0-only
#include "PluginEditor.h"

namespace
{
    // Monochrome: black and white, greys only for secondary text and tracks.
    const juce::Colour bg       { 0xff000000 };
    const juce::Colour card     { 0xff000000 };
    const juce::Colour cardEdge { 0xffffffff };
    const juce::Colour track    { 0xff3a3a3a };
    const juce::Colour textDim  { 0xff9a9a9a };
    const juce::Colour textHi   { 0xffffffff };

    const juce::Colour voiceColours[] = {
        textHi, textHi, textHi, textHi, textHi, textHi, textHi, textHi };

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
    setColour (juce::ComboBox::backgroundColourId, bg);
    setColour (juce::ComboBox::outlineColourId, cardEdge);
    setColour (juce::ComboBox::textColourId, textHi);
    setColour (juce::ComboBox::arrowColourId, textDim);
    setColour (juce::PopupMenu::backgroundColourId, bg);
    setColour (juce::PopupMenu::textColourId, textHi);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, textHi);
    setColour (juce::PopupMenu::highlightedTextColourId, bg);
    setColour (juce::TextButton::buttonColourId, bg);
    setColour (juce::TextButton::buttonOnColourId, textHi);
    setColour (juce::TextButton::textColourOffId, textHi);
    setColour (juce::TextButton::textColourOnId, bg);
    setColour (juce::Label::textColourId, textHi);
    setColour (juce::Label::outlineWhenEditingColourId, textHi);
    setColour (juce::TextEditor::backgroundColourId, bg);
    setColour (juce::TextEditor::textColourId, textHi);
    setColour (juce::TextEditor::highlightColourId, juce::Colour (0xff555555));
    setColour (juce::TextEditor::outlineColourId, textHi);
    setColour (juce::TextEditor::focusedOutlineColourId, textHi);
    setColour (juce::CaretComponent::caretColourId, textHi);
    setColour (juce::AlertWindow::backgroundColourId, bg);
    setColour (juce::AlertWindow::textColourId, textHi);
    setColour (juce::AlertWindow::outlineColourId, textHi);
    setColour (juce::Slider::rotarySliderFillColourId, textHi);
    setColour (juce::Slider::trackColourId, textHi);
    setColour (juce::Slider::textBoxTextColourId, textHi);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::ToggleButton::textColourId, textHi);
    setColour (juce::ToggleButton::tickColourId, textHi);
    setColour (juce::ToggleButton::tickDisabledColourId, textDim);
    setColour (juce::ScrollBar::thumbColourId, textHi);
}

// ---- square-cornered widgets ------------------------------------------------
void DrumSynthLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
                                                 bool over, bool down)
{
    const auto r = b.getLocalBounds().toFloat();
    const bool on = b.getToggleState() || down;
    g.setColour (on ? textHi : (over ? juce::Colour (0xff1c1c1c) : bg));
    g.fillRect (r);
    g.setColour (textHi);
    g.drawRect (r, 1.f);
}

juce::Font DrumSynthLookAndFeel::getTextButtonFont (juce::TextButton&, int h)
{
    return juce::Font (juce::FontOptions (juce::jmin (13.f, (float) h * 0.55f)));
}

void DrumSynthLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&)
{
    g.setColour (bg);
    g.fillRect (0, 0, w, h);
    g.setColour (textHi);
    g.drawRect (0, 0, w, h, 1);
    juce::Path arrow;
    const float ax = (float) w - 14.f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4.f, ay - 2.f, ax + 4.f, ay - 2.f, ax, ay + 3.f);
    g.fillPath (arrow);
}

void DrumSynthLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (1, 1, box.getWidth() - 24, box.getHeight() - 2);
    label.setFont (juce::Font (juce::FontOptions (13.f)));
}

void DrumSynthLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (bg);
    g.setColour (textHi);
    g.drawRect (0, 0, w, h, 1);
}

void DrumSynthLookAndFeel::drawTickBox (juce::Graphics& g, juce::Component&, float x, float y, float w, float h,
                                        bool ticked, bool, bool, bool)
{
    const juce::Rectangle<float> r (x, y, w, h);
    g.setColour (textHi);
    g.drawRect (r, 1.f);
    if (ticked)
        g.fillRect (r.reduced (4.f));
}

void DrumSynthLookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                                          int thumbStart, int thumbSize, bool, bool)
{
    g.setColour (textHi);
    if (vertical) g.fillRect (x + w / 2 - 1, thumbStart, 3, thumbSize);
    else          g.fillRect (thumbStart, y + h / 2 - 1, thumbSize, 3);
}

int DrumSynthLookAndFeel::getAlertWindowButtonHeight() { return 28; }

void DrumSynthLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                             float start, float end, juce::Slider& s)
{
    const auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (3.f);
    const float r = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const float angle = start + pos * (end - start);
    const auto col = s.findColour (juce::Slider::rotarySliderFillColourId);

    juce::Path arcTrack;
    arcTrack.addCentredArc (c.x, c.y, r - 2.f, r - 2.f, 0.f, start, end, true);
    g.setColour (track);
    g.strokePath (arcTrack, juce::PathStrokeType (3.f, juce::PathStrokeType::mitered, juce::PathStrokeType::butt));

    // bipolar knobs fill from the centre
    const bool bipolar = s.getProperties().getWithDefault ("bipolar", false);
    const float from = bipolar ? (start + end) * 0.5f : start;
    juce::Path val;
    val.addCentredArc (c.x, c.y, r - 2.f, r - 2.f, 0.f, juce::jmin (from, angle), juce::jmax (from, angle), true);
    g.setColour (col);
    g.strokePath (val, juce::PathStrokeType (3.f, juce::PathStrokeType::mitered, juce::PathStrokeType::butt));

    const auto body = juce::Rectangle<float> (r * 1.3f, r * 1.3f).withCentre (c);
    g.setColour (bg);
    g.fillEllipse (body);
    g.setColour (textHi);
    g.drawEllipse (body, 1.f);
    juce::Path tick;
    tick.addRectangle (-1.f, -r * 0.62f, 2.f, r * 0.42f);
    g.setColour (textHi);
    g.fillPath (tick, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
}

void DrumSynthLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float,
                                             float, juce::Slider::SliderStyle, juce::Slider& s)
{
    const auto b = juce::Rectangle<int> (x, y, w, h).toFloat();
    const auto rail = juce::Rectangle<float> (4.f, b.getHeight()).withCentre (b.getCentre());
    g.setColour (track);
    g.fillRect (rail);
    g.setColour (s.findColour (juce::Slider::trackColourId));
    g.fillRect (rail.withTop (pos));
    const auto thumb = juce::Rectangle<float> (b.getWidth() * 0.8f, 8.f).withCentre ({ b.getCentreX(), pos });
    g.setColour (bg);
    g.fillRect (thumb);
    g.setColour (textHi);
    g.drawRect (thumb, 1.f);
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
    auto b = getLocalBounds().toFloat();
    g.setColour (card);
    g.fillRect (b);
    g.setColour (cardEdge);
    g.drawRect (b, 1.f);
    // inverted title strip
    g.fillRect (b.removeFromTop (22.f));
    g.setColour (bg);
    g.setFont (juce::Font (juce::FontOptions (12.f, juce::Font::bold)));
    g.drawText (title.toUpperCase(), 10, 0, getWidth() - 20, 22, juce::Justification::centredLeft);
}

//==============================================================================
TriggerPad::TriggerPad (const juce::String& n, juce::Colour c, std::function<void()> f)
    : name (n), colour (c), onHit (std::move (f)) {}

void TriggerPad::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (2.f);
    g.setColour (bg.interpolatedWith (textHi, glow));
    g.fillRect (b);
    g.setColour (textHi);
    g.drawRect (b, 1.f);
    g.setColour (glow > 0.5f ? bg : textHi);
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
    master.setColour (juce::Slider::trackColourId, textHi);
    addAndMakeVisible (master);
    masterAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "master", master);

    if (auto* nm = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter ("note_map")))
        noteMap.addItemList (nm->choices, 1);
    addAndMakeVisible (noteMap);
    noteMapAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "note_map", noteMap);

    if (auto* os = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter ("oversampling")))
        oversampling.addItemList (os->choices, 1);
    oversampling.setTooltip ("Runs the voices at 2x or 4x the engine rate to reduce aliasing. "
                             "Off is identical to the original engine; with it on, hi-hats and "
                             "cymbals lose their aliasing and sound cleaner and slightly quieter.");
    addAndMakeVisible (oversampling);
    oversamplingAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "oversampling", oversampling);
    oversamplingLabel.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    oversamplingLabel.setColour (juce::Label::textColourId, textDim);
    oversamplingLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (oversamplingLabel);

    auto setupHeaderKnob = [this] (juce::Slider& s, juce::Label& l, const char* id, const char* tip)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setPopupDisplayEnabled (true, true, this);
        s.setTooltip (tip);
        addAndMakeVisible (s);
        l.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        l.setColour (juce::Label::textColourId, textDim);
        l.setJustificationType (juce::Justification::centredRight);
        addAndMakeVisible (l);
        return std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, s);
    };
    characterAtt = setupHeaderKnob (character, characterLabel, "character",
        "Analog character: each voice's pitch and filter cutoff drift slowly on their own, and the outputs "
        "go through a gentle saturating output stage. 0 % is the original engine sound.");
    varianceAtt = setupHeaderKnob (variance, varianceLabel, "variance",
        "Variance: every hit gets a small random change of pitch (up to about 18 cents), filter cutoff "
        "(up to 10 %) and level (up to 1.5 dB), so repeated hits are never identical. 0 % is off.");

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
    g.setColour (bg);
    g.fillRect (header);
    g.setColour (textHi);
    g.fillRect (header.removeFromBottom (1.f));
    g.setColour (textHi);
    g.setFont (juce::Font (juce::FontOptions (24.f, juce::Font::bold)));
    g.drawText (juce::String (JucePlugin_Name).toUpperCase(), 18, 4, 300, 28, juce::Justification::centredLeft);
    g.setColour (textDim);
    g.setFont (11.f);
    g.drawText ("six-voice drum synthesizer", 19, 30, 200, 14, juce::Justification::centredLeft);

    auto right = getLocalBounds().removeFromRight (250).withTrimmedTop (52);
    g.setColour (bg);
    g.fillRect (right);
    g.setColour (textHi);
    g.fillRect (right.removeFromLeft (1));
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
    oversampling.setBounds (header.removeFromRight (78).reduced (6, 13));
    oversamplingLabel.setBounds (header.removeFromRight (104).reduced (0, 13));
    variance.setBounds (header.removeFromRight (46).reduced (4, 6));
    varianceLabel.setBounds (header.removeFromRight (68).reduced (0, 13));
    character.setBounds (header.removeFromRight (46).reduced (4, 6));
    characterLabel.setBounds (header.removeFromRight (78).reduced (0, 13));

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
