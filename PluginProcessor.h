#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>

class BurstProcessor : public juce::AudioProcessor
{
public:
    enum class State { Safe = 0, Firing, Ricochet };

    BurstProcessor();
    ~BurstProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Burst"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<int> uiState { 0 };       // for the editor
    std::atomic<float> uiRepeatPulse { 0.0f }; // flashes on each repeat

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // Note-division tables (in beats, 1 beat = quarter note)
    static constexpr double rateBeats[5]    = { 1.0, 0.5, 0.25, 0.125, 0.0625 };   // 1/4 .. 1/64
    static constexpr double panBeats[5]     = { 4.0, 2.0, 1.0, 0.5, 0.25 };        // 1/1 .. 1/16 (cycle length)
    static constexpr double ricoBeats[4]    = { 0.25, 0.5, 1.0, 2.0 };             // 1/16 .. 1/2

private:
    static constexpr int maxHistory = 1 << 20; // ~ 21 s @ 48k, enough for 1/4 at 20 bpm... clamped anyway
    juce::AudioBuffer<float> history, frozen;
    int writePos = 0;
    int frozenLen = 0;

    State state = State::Safe;
    bool wasTriggered = false;

    double sr = 44100.0;
    double readPos = 0.0;
    double heldSamples = 0.0;
    double ricoRemaining = 0.0, ricoTotal = 1.0;
    float windowScale = 1.0f; // chaos / ricochet shrink of the current repeat
    bool skipRepeat = false;
    float repeatPanOffset = 0.0f;
    float repeatPitch = 1.0f;
    double fallbackPanPhase = 0.0;

    float fade = 0.0f;   // wet crossfade (0 = dry, 1 = stutter) to avoid clicks
    float lastHeat = 0.0f;
    juce::Random rng;

    std::atomic<float>*pTrigger, *pRate, *pChaos, *pMix, *pSat, *pPan, *pRico, *pPitch,
                      *pPanRate, *pPanDepth, *pPanShape, *pRicoTime;

    void startRepeat (float chaos, bool ricochetActive);
    void freeze (int len);
};
