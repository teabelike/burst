#pragma once
#include "PluginProcessor.h"

namespace col
{
    const juce::Colour bg     { 0xff111317 };
    const juce::Colour panel  { 0xff1c1f26 };
    const juce::Colour edge   { 0xff2c313b };
    const juce::Colour accent { 0xffff4d1c };
    const juce::Colour amber  { 0xffffc23a };
    const juce::Colour text   { 0xffe9e9ec };
    const juce::Colour dim    { 0xff7b8190 };
}

class BurstLook : public juce::LookAndFeel_V4
{
public:
    BurstLook();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
};

class StateDisplay : public juce::Component
{
public:
    void paint (juce::Graphics&) override;
    void setState (int s, float pulse);
private:
    int state = 0;
    float bars[24] {};
    juce::Random rng;
};

// A row of mutually exclusive buttons bound to a choice parameter
class ChoiceRow : public juce::Component
{
public:
    ChoiceRow (juce::AudioProcessorValueTreeState&, const juce::String& paramID, int radioGroup);
    void resized() override;
    void sync();
private:
    juce::RangedAudioParameter* param;
    juce::OwnedArray<juce::TextButton> buttons;
};

class BurstEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit BurstEditor (BurstProcessor&);
    ~BurstEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void setTrigger (bool);
    void addKnob (juce::Slider&, const juce::String& id,
                  std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>&, const juce::String& suffix);

    BurstProcessor& proc;
    BurstLook look;

    StateDisplay display;
    juce::TextButton satBtn { "SATURATION" }, panBtn { "AUTO PAN" }, ricoBtn { "RICOCHET" }, pitchBtn { "PITCH DROP" };
    juce::TextButton triggerBtn { "TRIGGER" }, smoothBtn { "SMOOTH" }, hardBtn { "HARD" };
    juce::Slider chaos, mix, depth;
    juce::Label chaosLbl, mixLbl, depthLbl, modesLbl, rateLbl, panLbl, ricoLbl, hintLbl;
    ChoiceRow rateRow, panRow, ricoRow;

    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<BA> satA, panA, ricoA, pitchA;
    std::unique_ptr<SA> chaosA, mixA, depthA;

    juce::Rectangle<int> modesRect, centerRect, rightRect;
    bool triggerHeld = false;
    float pulse = 0.0f;
};
