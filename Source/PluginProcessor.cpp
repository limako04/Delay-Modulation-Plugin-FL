#include "PluginProcessor.h"

static const juce::StringArray kTimes { "1/64", "1/32", "1/16", "1/8", "1/4", "1/2", "1/1" };
static const float kDenoms[] { 64.f, 32.f, 16.f, 8.f, 4.f, 2.f, 1.f };

juce::AudioProcessorValueTreeState::ParameterLayout ModDelayProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "time", 1 }, "Time", kTimes, 3));
    p.push_back (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { "depth", 1 }, "Depth", 0, 127, 64));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "rate", 1 },
        "Mod Rate", juce::NormalisableRange<float> (0.05f, 10.f, 0.01f, 0.5f), 0.8f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "modamt", 1 },
        "Mod Amount (ms)", juce::NormalisableRange<float> (0.f, 10.f, 0.01f), 3.f));
    return { p.begin(), p.end() };
}

ModDelayProcessor::ModDelayProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout()) {}

bool ModDelayProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    auto o = l.getMainOutputChannelSet();
    return (o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono()) && o == l.getMainInputChannelSet();
}

void ModDelayProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    delayBuf.setSize (2, (int) (sr * 14.0) + 8);
    delayBuf.clear();
    writePos = 0; lfoPhase = 0.f;
    smoothedDelay[0] = smoothedDelay[1] = 0.f;
}

void ModDelayProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    double bpm = 120.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto b = pos->getBpm()) if (*b > 20.0) bpm = *b;

    const int idx = (int) apvts.getRawParameterValue ("time")->load();
    const float depth = apvts.getRawParameterValue ("depth")->load() / 127.f;
    const float rate = apvts.getRawParameterValue ("rate")->load();
    const float modMs = apvts.getRawParameterValue ("modamt")->load();

    const float targetDelay = (float) ((60.0 / bpm) * 4.0 / kDenoms[idx] * sr);
    const float feedback = depth * 0.85f;
    const float wet = depth;
    const int size = delayBuf.getNumSamples();
    const int nCh = juce::jmin (buffer.getNumChannels(), 2);
    const int n = buffer.getNumSamples();
    const float phaseInc = rate / (float) sr;
    const float startPhase = lfoPhase;

    for (int ch = 0; ch < nCh; ++ch)
    {
        auto* x = buffer.getWritePointer (ch);
        auto* d = delayBuf.getWritePointer (ch);
        float ph = startPhase;
        float sd = smoothedDelay[ch] <= 0.f ? targetDelay : smoothedDelay[ch];
        int w = writePos;
        for (int i = 0; i < n; ++i)
        {
            sd += (targetDelay - sd) * 0.0008f;
            float mod = std::sin (juce::MathConstants<float>::twoPi * ph) * modMs * 0.001f * (float) sr;
            float dl = juce::jlimit (1.f, (float) size - 4.f, sd + mod);
            float rp = (float) w - dl;
            if (rp < 0.f) rp += (float) size;
            int i0 = (int) rp; int i1 = (i0 + 1) % size; float fr = rp - (float) i0;
            float y = d[i0] * (1.f - fr) + d[i1] * fr;
            float in = x[i];
            d[w] = in + y * feedback;
            x[i] = in + y * wet;
            if (++w >= size) w = 0;
            ph += phaseInc; if (ph >= 1.f) ph -= 1.f;
        }
        smoothedDelay[ch] = sd;
        if (ch == nCh - 1) { writePos = w; lfoPhase = ph; }
    }
}

void ModDelayProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}
void ModDelayProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size)) apvts.replaceState (juce::ValueTree::fromXml (*xml));
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ModDelayProcessor(); }
