#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

APVTS::ParameterLayout BurstProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    using namespace juce;

    p.push_back (std::make_unique<AudioParameterBool>  (ParameterID { "trigger", 1 }, "Trigger", false));
    p.push_back (std::make_unique<AudioParameterChoice>(ParameterID { "rate", 1 },    "Trigger Rate",
                    StringArray { "1/4", "1/8", "1/16", "1/32", "1/64" }, 2));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "chaos", 1 },   "Chaos",
                    NormalisableRange<float> (0.0f, 1.0f), 0.0f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 },     "Mix",
                    NormalisableRange<float> (0.0f, 1.0f), 1.0f));
    p.push_back (std::make_unique<AudioParameterBool>  (ParameterID { "saturation", 1 }, "Saturation", false));
    p.push_back (std::make_unique<AudioParameterBool>  (ParameterID { "autopan", 1 },    "Auto Pan", false));
    p.push_back (std::make_unique<AudioParameterBool>  (ParameterID { "ricochet", 1 },   "Ricochet", false));
    p.push_back (std::make_unique<AudioParameterBool>  (ParameterID { "pitchdrop", 1 },  "Pitch Drop", false));
    p.push_back (std::make_unique<AudioParameterChoice>(ParameterID { "panrate", 1 },  "Pan Rate",
                    StringArray { "1/1", "1/2", "1/4", "1/8", "1/16" }, 2));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "pandepth", 1 }, "Pan Depth",
                    NormalisableRange<float> (0.0f, 1.0f), 0.7f));
    p.push_back (std::make_unique<AudioParameterChoice>(ParameterID { "panshape", 1 }, "Pan Shape",
                    StringArray { "Smooth", "Hard" }, 0));
    p.push_back (std::make_unique<AudioParameterChoice>(ParameterID { "ricotime", 1 }, "Ricochet Time",
                    StringArray { "1/16", "1/8", "1/4", "1/2" }, 1));

    return { p.begin(), p.end() };
}

BurstProcessor::BurstProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "BURST", createLayout())
{
    pTrigger  = apvts.getRawParameterValue ("trigger");
    pRate     = apvts.getRawParameterValue ("rate");
    pChaos    = apvts.getRawParameterValue ("chaos");
    pMix      = apvts.getRawParameterValue ("mix");
    pSat      = apvts.getRawParameterValue ("saturation");
    pPan      = apvts.getRawParameterValue ("autopan");
    pRico     = apvts.getRawParameterValue ("ricochet");
    pPitch    = apvts.getRawParameterValue ("pitchdrop");
    pPanRate  = apvts.getRawParameterValue ("panrate");
    pPanDepth = apvts.getRawParameterValue ("pandepth");
    pPanShape = apvts.getRawParameterValue ("panshape");
    pRicoTime = apvts.getRawParameterValue ("ricotime");
}

bool BurstProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    auto out = l.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono())
           && out == l.getMainInputChannelSet();
}

void BurstProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    history.setSize (2, maxHistory);
    frozen.setSize (2, maxHistory);
    history.clear();
    frozen.clear();
    writePos = 0;
    frozenLen = 0;
    state = State::Safe;
    wasTriggered = false;
    fade = 0.0f;
    readPos = 0.0;
}

void BurstProcessor::freeze (int len)
{
    frozenLen = juce::jlimit (64, maxHistory - 1, len);
    for (int ch = 0; ch < 2; ++ch)
    {
        auto* src = history.getReadPointer (ch);
        auto* dst = frozen.getWritePointer (ch);
        for (int i = 0; i < frozenLen; ++i)
            dst[i] = src[(writePos - frozenLen + i + maxHistory) % maxHistory];
    }
}

void BurstProcessor::startRepeat (float chaos, bool ricochetActive)
{
    windowScale = ricochetActive ? juce::jmax (0.1, ricoRemaining / ricoTotal) : 1.0f;
    skipRepeat = rng.nextFloat() < chaos * 0.45f;

    if (rng.nextFloat() < chaos * 0.5f)
        windowScale *= rng.nextBool() ? 0.5f : 0.25f;

    repeatPitch = 1.0f;
    if (rng.nextFloat() < chaos * 0.3f)
        repeatPitch = std::pow (2.0f, (float) (rng.nextInt (9) - 4) / 12.0f);

    repeatPanOffset = (rng.nextFloat() * 2.0f - 1.0f) * chaos * 0.9f;
    uiRepeatPulse.store (1.0f);
}

void BurstProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = juce::jmin (2, buffer.getNumChannels());
    const int n = buffer.getNumSamples();

    double bpm = 120.0;
    double ppq = 0.0;
    bool havePpq = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = juce::jmax (20.0, *b);
            if (auto q = pos->getPpqPosition()) { ppq = *q; havePpq = pos->getIsPlaying(); }
        }

    const double samplesPerBeat = sr * 60.0 / bpm;
    const bool trig   = pTrigger->load() > 0.5f;
    const float chaos = pChaos->load();
    const float mix   = pMix->load();
    const bool useSat = pSat->load() > 0.5f, usePan = pPan->load() > 0.5f,
               useRico = pRico->load() > 0.5f, usePitch = pPitch->load() > 0.5f;
    const double panCycle = panBeats[juce::jlimit (0, 4, (int) pPanRate->load())] * samplesPerBeat;
    const float panDepth = pPanDepth->load();
    const bool hardPan = pPanShape->load() > 0.5f;

    if (trig && ! wasTriggered)
    {
        freeze ((int) (rateBeats[juce::jlimit (0, 4, (int) pRate->load())] * samplesPerBeat));
        readPos = 0.0;
        heldSamples = 0.0;
        state = State::Firing;
        startRepeat (chaos, false);
    }
    else if (! trig && wasTriggered)
    {
        if (useRico)
        {
            ricoTotal = ricoRemaining = ricoBeats[juce::jlimit (0, 3, (int) pRicoTime->load())] * samplesPerBeat;
            state = State::Ricochet;
        }
        else
            state = State::Safe;
    }
    wasTriggered = trig;
    uiState.store ((int) state);

    const float fadeStep = 1.0f / (float) (sr * 0.004);

    for (int i = 0; i < n; ++i)
    {
        float in[2] = { 0, 0 };
        for (int ch = 0; ch < numCh; ++ch) in[ch] = buffer.getReadPointer (ch)[i];
        if (numCh == 1) in[1] = in[0];

        // record into history
        history.setSample (0, writePos, in[0]);
        history.setSample (1, writePos, in[1]);
        writePos = (writePos + 1) % maxHistory;

        const float target = (state != State::Safe) ? 1.0f : 0.0f;
        fade += juce::jlimit (-fadeStep, fadeStep, target - fade);

        float wet[2] = { 0, 0 };

        if (fade > 0.0001f && frozenLen > 0)
        {
            double windowLen = juce::jmax (48.0, frozenLen * (double) windowScale);

            if (readPos >= windowLen)
            {
                readPos = std::fmod (readPos, windowLen);
                startRepeat (chaos, state == State::Ricochet);
                windowLen = juce::jmax (48.0, frozenLen * (double) windowScale);
            }

            if (! skipRepeat)
            {
                const int i0 = juce::jmin ((int) readPos, frozenLen - 1);
                const int i1 = juce::jmin (i0 + 1, frozenLen - 1);
                const float fr = (float) (readPos - (double) i0);
                for (int ch = 0; ch < 2; ++ch)
                {
                    auto* f = frozen.getReadPointer (ch);
                    wet[ch] = f[i0] + (f[i1] - f[i0]) * fr;
                }
                // tiny fades at the loop edges so repeats don't click
                const float edge = 48.0f;
                float env = juce::jmin (1.0f, (float) readPos / edge, (float) (windowLen - readPos) / edge);
                env = juce::jmax (0.0f, env);
                if (state == State::Ricochet)
                    env *= (float) (ricoRemaining / ricoTotal);
                wet[0] *= env; wet[1] *= env;
            }

            if (useSat)
            {
                const float heat = (float) juce::jmin (1.0, heldSamples / (sr * 2.0));
                const float drive = 1.5f + heat * 6.0f;
                const float norm = 1.0f / std::tanh (drive);
                for (auto& w : wet) w = std::tanh (w * drive) * norm;
            }

            float gL = 1.0f, gR = 1.0f;
            float p = repeatPanOffset;
            if (usePan)
            {
                double phase;
                if (havePpq) phase = std::fmod ((ppq + (double) i / samplesPerBeat) * samplesPerBeat / panCycle, 1.0);
                else { fallbackPanPhase += 1.0 / panCycle; fallbackPanPhase -= std::floor (fallbackPanPhase); phase = fallbackPanPhase; }
                float lfo = (float) std::sin (juce::MathConstants<double>::twoPi * phase);
                if (hardPan) lfo = std::tanh (lfo * 8.0f);
                p += lfo * panDepth;
            }
            p = juce::jlimit (-1.0f, 1.0f, p);
            gL = 1.0f - juce::jmax (0.0f, p);
            gR = 1.0f + juce::jmin (0.0f, p);
            wet[0] *= gL; wet[1] *= gR;

            double speed = (double) repeatPitch;
            if (usePitch)
                speed *= juce::jmax (0.35, 1.0 - (heldSamples / (sr * 1.5)) * 0.65);
            readPos += speed;
            heldSamples += 1.0;

            if (state == State::Ricochet && --ricoRemaining <= 0.0)
                state = State::Safe;
        }

        const float w = mix * fade;
        for (int ch = 0; ch < numCh; ++ch)
        {
            const float dry = in[ch];
            buffer.getWritePointer (ch)[i] = dry * (1.0f - w) + wet[ch] * w;
        }
    }

}

juce::AudioProcessorEditor* BurstProcessor::createEditor() { return new BurstEditor (*this); }

void BurstProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void BurstProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BurstProcessor(); }
