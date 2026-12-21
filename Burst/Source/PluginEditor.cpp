#include "PluginEditor.h"

//==============================================================================
BurstLook::BurstLook()
{
    setColour (juce::Slider::textBoxTextColourId, col::amber);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::black.withAlpha (0.4f));
    setColour (juce::Slider::textBoxOutlineColourId, col::edge);
    setColour (juce::Label::textColourId, col::text);
}

void BurstLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                  float a0, float a1, juce::Slider&)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    auto c = b.getCentre();
    const float ang = a0 + pos * (a1 - a0);

    // tick ring
    const int ticks = 24;
    for (int i = 0; i < ticks; ++i)
    {
        const float t = (float) i / (ticks - 1);
        const float a = a0 + t * (a1 - a0);
        const bool on = t <= pos + 0.001f;
        g.setColour (on ? col::accent : col::edge);
        juce::Path p;
        p.addRectangle (-1.5f, -r, 3.0f, r * 0.16f);
        g.fillPath (p, juce::AffineTransform::rotation (a).translated (c.x, c.y));
    }

    const float kr = r * 0.74f;
    g.setColour (juce::Colour (0xff2b2f38));
    g.fillEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2);
    g.setColour (juce::Colour (0xff434a57));
    g.drawEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2, 2.0f);
    g.setColour (juce::Colour (0xff3a404c));
    g.drawEllipse (c.x - kr * 0.6f, c.y - kr * 0.6f, kr * 1.2f, kr * 1.2f, 1.0f);

    juce::Path ptr;
    ptr.addRoundedRectangle (-2.5f, -kr + 3.0f, 5.0f, kr * 0.5f, 2.0f);
    g.setColour (col::amber);
    g.fillPath (ptr, juce::AffineTransform::rotation (ang).translated (c.x, c.y));
}

void BurstLook::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    const bool isTrigger = b.getName() == "trigger";

    juce::Colour fill = isTrigger ? (down ? col::accent.darker (0.4f) : col::accent)
                                  : on ? col::amber : juce::Colour (0xff262a33);
    if (over && ! on && ! isTrigger) fill = fill.brighter (0.12f);

    g.setColour (fill);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (col::edge.brighter (0.2f));
    g.drawRoundedRectangle (r, 4.0f, 1.5f);
}

void BurstLook::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    const bool isTrigger = b.getName() == "trigger";
    g.setColour (isTrigger ? juce::Colours::white : b.getToggleState() ? juce::Colour (0xff15171c) : col::text);
    g.setFont (juce::FontOptions (isTrigger ? 26.0f : 12.5f, juce::Font::bold));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred, 1);
}

//==============================================================================
void StateDisplay::setState (int s, float pulse)
{
    state = s;
    for (auto& v : bars) v *= 0.86f;
    if (pulse > 0.5f)
        for (auto& v : bars) v = juce::jmax (v, rng.nextFloat() * (s == 2 ? 0.6f : 1.0f));
    repaint();
}

void StateDisplay::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff0b0c0f));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (col::edge);
    g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.5f);

    const char* names[] = { "SAFE", "FIRING", "RICOCHET" };
    const juce::Colour cs[] = { col::dim, col::accent, col::amber };

    // bar field
    auto field = r.reduced (16.0f, 14.0f);
    const float bw = field.getWidth() / 24.0f;
    for (int i = 0; i < 24; ++i)
    {
        const float h = 6.0f + bars[i] * (field.getHeight() - 6.0f);
        g.setColour (cs[state].withAlpha (state == 0 ? 0.25f : 0.35f + 0.5f * bars[i]));
        g.fillRect (field.getX() + i * bw + 2.0f, field.getBottom() - h, bw - 4.0f, h);
    }

    g.setColour (cs[state]);
    g.setFont (juce::FontOptions (44.0f, juce::Font::bold));
    g.drawText (names[state], getLocalBounds(), juce::Justification::centred);
}

//==============================================================================
ChoiceRow::ChoiceRow (juce::AudioProcessorValueTreeState& apvts, const juce::String& id, int group)
    : param (apvts.getParameter (id))
{
    auto* c = dynamic_cast<juce::AudioParameterChoice*> (param);
    for (int i = 0; i < c->choices.size(); ++i)
    {
        auto* b = buttons.add (new juce::TextButton (c->choices[i]));
        b->setClickingTogglesState (true);
        b->setRadioGroupId (group);
        b->onClick = [this, i]
        {
            param->beginChangeGesture();
            param->setValueNotifyingHost (param->convertTo0to1 ((float) i));
            param->endChangeGesture();
        };
        addAndMakeVisible (b);
    }
    sync();
}

void ChoiceRow::sync()
{
    const int idx = juce::roundToInt (param->convertFrom0to1 (param->getValue()));
    for (int i = 0; i < buttons.size(); ++i)
        buttons[i]->setToggleState (i == idx, juce::dontSendNotification);
}

void ChoiceRow::resized()
{
    auto r = getLocalBounds();
    const int w = r.getWidth() / buttons.size();
    for (auto* b : buttons) b->setBounds (r.removeFromLeft (w).reduced (2, 0));
}

//==============================================================================
BurstEditor::BurstEditor (BurstProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      rateRow (p.apvts, "rate", 101), panRow (p.apvts, "panrate", 102), ricoRow (p.apvts, "ricotime", 103)
{
    setLookAndFeel (&look);
    setSize (560, 640);

    addAndMakeVisible (display);

    auto setupToggle = [this] (juce::TextButton& b, const juce::String& id, std::unique_ptr<BA>& att)
    {
        b.setClickingTogglesState (true);
        addAndMakeVisible (b);
        att = std::make_unique<BA> (proc.apvts, id, b);
    };
    setupToggle (satBtn, "saturation", satA);
    setupToggle (panBtn, "autopan", panA);
    setupToggle (ricoBtn, "ricochet", ricoA);
    setupToggle (pitchBtn, "pitchdrop", pitchA);

    // Smooth / Hard act as a radio pair on the pan shape choice
    for (auto* b : { &smoothBtn, &hardBtn })
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (104);
        addAndMakeVisible (b);
    }
    auto setShape = [this] (int i)
    {
        auto* prm = proc.apvts.getParameter ("panshape");
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 ((float) i));
        prm->endChangeGesture();
    };
    smoothBtn.onClick = [setShape] { setShape (0); };
    hardBtn.onClick   = [setShape] { setShape (1); };

    triggerBtn.setName ("trigger");
    triggerBtn.onStateChange = [this]
    {
        const bool down = triggerBtn.isDown();
        if (down != triggerHeld) setTrigger (down);
    };
    addAndMakeVisible (triggerBtn);

    addKnob (chaos, "chaos", chaosA, " %");
    addKnob (mix, "mix", mixA, " %");
    addKnob (depth, "pandepth", depthA, " %");

    auto label = [this] (juce::Label& l, const juce::String& t, float size = 12.0f, juce::Justification j = juce::Justification::centred)
    {
        l.setText (t, juce::dontSendNotification);
        l.setJustificationType (j);
        l.setFont (juce::FontOptions (size, juce::Font::bold));
        l.setColour (juce::Label::textColourId, size > 14.0f ? col::text : col::dim);
        addAndMakeVisible (l);
    };
    label (chaosLbl, "CHAOS", 18.0f);
    label (mixLbl, "MIX");
    label (depthLbl, "DEPTH");
    label (modesLbl, "MODES", 12.0f, juce::Justification::left);
    label (rateLbl, "TRIGGER RATE", 12.0f, juce::Justification::left);
    label (panLbl, "AUTO PAN RATE", 12.0f, juce::Justification::left);
    label (ricoLbl, "RICOCHET TIME", 12.0f, juce::Justification::left);
    label (hintLbl, "Hold TRIGGER to fire. Automate or MIDI-link it in FL.", 11.0f);

    addAndMakeVisible (rateRow);
    addAndMakeVisible (panRow);
    addAndMakeVisible (ricoRow);

    smoothBtn.setToggleState (proc.apvts.getRawParameterValue ("panshape")->load() < 0.5f, juce::dontSendNotification);
    hardBtn.setToggleState (proc.apvts.getRawParameterValue ("panshape")->load() > 0.5f, juce::dontSendNotification);

    startTimerHz (30);
}

BurstEditor::~BurstEditor() { setLookAndFeel (nullptr); }

void BurstEditor::setTrigger (bool on)
{
    triggerHeld = on;
    auto* prm = proc.apvts.getParameter ("trigger");
    if (on) prm->beginChangeGesture();
    prm->setValueNotifyingHost (on ? 1.0f : 0.0f);
    if (! on) prm->endChangeGesture();
}

void BurstEditor::addKnob (juce::Slider& s, const juce::String& id, std::unique_ptr<SA>& att, const juce::String& suffix)
{
    s.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    s.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 22);
    s.setTextValueSuffix (suffix);
    s.setNumDecimalPlacesToDisplay (0);
    s.setDoubleClickReturnValue (true, id == "mix" ? 1.0 : id == "pandepth" ? 0.7 : 0.0);
    s.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + " %"; };
    s.valueFromTextFunction = [] (const juce::String& t) { return t.getDoubleValue() / 100.0; };
    addAndMakeVisible (s);
    att = std::make_unique<SA> (proc.apvts, id, s);
}

void BurstEditor::paint (juce::Graphics& g)
{
    g.fillAll (col::bg);

    // header
    auto head = getLocalBounds().removeFromTop (56);
    g.setColour (col::amber);
    g.fillRect (head);
    g.setColour (juce::Colour (0xff15171c));
    g.setFont (juce::FontOptions (36.0f, juce::Font::bold));
    g.drawText ("BURST", head.reduced (16, 0), juce::Justification::centredLeft);
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.drawText ("STUTTER / GLITCH", head.reduced (16, 0), juce::Justification::centredRight);

    for (auto r : { modesRect, centerRect, rightRect })
    {
        g.setColour (col::panel);
        g.fillRoundedRectangle (r.toFloat(), 6.0f);
        g.setColour (col::edge);
        g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 6.0f, 1.5f);
    }
}

void BurstEditor::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (56);
    r.reduce (12, 12);
    display.setBounds (r.removeFromTop (150));
    r.removeFromTop (12);

    modesRect  = r.removeFromLeft (170);
    r.removeFromLeft (10);
    rightRect  = r.removeFromRight (190);
    r.removeFromRight (10);
    centerRect = r;

    // modes
    auto m = modesRect.reduced (12);
    modesLbl.setBounds (m.removeFromTop (18));
    for (auto* b : { &satBtn, &panBtn, &ricoBtn, &pitchBtn })
    {
        b->setBounds (m.removeFromTop (38));
        m.removeFromTop (8);
    }
    m.removeFromTop (6);
    triggerBtn.setBounds (m.removeFromBottom (64).withTrimmedTop (0));

    // centre
    auto c = centerRect.reduced (10);
    chaos.setBounds (c.removeFromTop (150));
    chaosLbl.setBounds (c.removeFromTop (24));
    c.removeFromTop (8);
    auto mixArea = c.removeFromTop (110).withSizeKeepingCentre (110, 110);
    mix.setBounds (mixArea);
    mixLbl.setBounds (c.removeFromTop (18));
    hintLbl.setBounds (centerRect.reduced (6).removeFromBottom (30));

    // right
    auto q = rightRect.reduced (10);
    rateLbl.setBounds (q.removeFromTop (18));
    rateRow.setBounds (q.removeFromTop (30));
    q.removeFromTop (10);
    panLbl.setBounds (q.removeFromTop (18));
    panRow.setBounds (q.removeFromTop (30));
    q.removeFromTop (6);
    depth.setBounds (q.removeFromTop (84));
    depthLbl.setBounds (q.removeFromTop (16));
    q.removeFromTop (6);
    auto shape = q.removeFromTop (30);
    smoothBtn.setBounds (shape.removeFromLeft (shape.getWidth() / 2).reduced (2, 0));
    hardBtn.setBounds (shape.reduced (2, 0));
    q.removeFromTop (10);
    ricoLbl.setBounds (q.removeFromTop (18));
    ricoRow.setBounds (q.removeFromTop (30));
}

void BurstEditor::timerCallback()
{
    pulse = proc.uiRepeatPulse.exchange (0.0f);
    display.setState (proc.uiState.load(), pulse);
    rateRow.sync();
    panRow.sync();
    ricoRow.sync();
    const bool hard = proc.apvts.getRawParameterValue ("panshape")->load() > 0.5f;
    smoothBtn.setToggleState (! hard, juce::dontSendNotification);
    hardBtn.setToggleState (hard, juce::dontSendNotification);
}
