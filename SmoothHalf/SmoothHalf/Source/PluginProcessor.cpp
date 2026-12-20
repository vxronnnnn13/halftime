#include "PluginProcessor.h"
#include "PluginEditor.h"

using APF = juce::AudioParameterFloat;
using Range = juce::NormalisableRange<float>;

juce::AudioProcessorValueTreeState::ParameterLayout SmoothHalfAudioProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "engage", 1 }, "Half Time", false));
    l.add (std::make_unique<APF> (juce::ParameterID { "speed", 1 }, "Speed", Range (0.25f, 1.0f, 0.001f), 0.5f));
    l.add (std::make_unique<APF> (juce::ParameterID { "glide", 1 }, "Glide", Range (10.f, 3000.f, 0.1f, 0.4f), 250.f,
                                  juce::AudioParameterFloatAttributes().withLabel ("ms")));
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "window", 1 }, "Window",
                                  juce::StringArray { "Free", "1/16", "1/8", "1/4", "1/2", "1 Bar", "2 Bars" }, 4));
    l.add (std::make_unique<APF> (juce::ParameterID { "freems", 1 }, "Free Window", Range (50.f, 4000.f, 1.f, 0.5f), 500.f,
                                  juce::AudioParameterFloatAttributes().withLabel ("ms")));
    l.add (std::make_unique<APF> (juce::ParameterID { "xfade", 1 }, "Crossfade", Range (1.f, 100.f, 0.1f, 0.6f), 20.f,
                                  juce::AudioParameterFloatAttributes().withLabel ("ms")));
    l.add (std::make_unique<APF> (juce::ParameterID { "mix", 1 }, "Mix", Range (0.f, 1.f, 0.001f), 1.f));
    l.add (std::make_unique<APF> (juce::ParameterID { "output", 1 }, "Output", Range (-12.f, 12.f, 0.1f), 0.f,
                                  juce::AudioParameterFloatAttributes().withLabel ("dB")));
    return l;
}

SmoothHalfAudioProcessor::SmoothHalfAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    pEngage = apvts.getRawParameterValue ("engage");
    pSpeed  = apvts.getRawParameterValue ("speed");
    pGlide  = apvts.getRawParameterValue ("glide");
    pWindow = apvts.getRawParameterValue ("window");
    pFreeMs = apvts.getRawParameterValue ("freems");
    pXfade  = apvts.getRawParameterValue ("xfade");
    pMix    = apvts.getRawParameterValue ("mix");
    pOut    = apvts.getRawParameterValue ("output");
}

void SmoothHalfAudioProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate;
    engine.prepare (sampleRate, 2);
}

bool SmoothHalfAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void SmoothHalfAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numCh = juce::jmin (buffer.getNumChannels(), 2);

    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    HalfTimeEngine::Params p;
    p.engaged  = pEngage->load() > 0.5f;
    p.speed    = pSpeed->load();
    p.glideMs  = pGlide->load();
    p.xfadeMs  = pXfade->load();
    p.mix      = pMix->load();
    p.outputDb = pOut->load();

    // --- timing: sync ke tempo host kalau ada ---
    double bpm = 120.0, bar = 4.0;
    bool bpmKnown = false, playing = false;
    juce::Optional<double> ppq;
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) { bpm = juce::jmax (20.0, *b); bpmKnown = true; }
            if (auto ts = pos->getTimeSignature())
                bar = ts->numerator * 4.0 / juce::jmax (1, ts->denominator);
            playing = pos->getIsPlaying();
            ppq = pos->getPpqPosition();
        }
    }

    static const double beatsFor[] = { 0.0, 0.25, 0.5, 1.0, 2.0, -1.0, -2.0 }; // negatif = kelipatan bar
    const double e = beatsFor[juce::jlimit (0, 6, (int) pWindow->load())];
    const double beats = e < 0.0 ? -e * bar : e;

    HalfTimeEngine::Timing t;
    t.windowBeats = beats;
    t.hostSync = beats > 0.0 && playing && ppq.hasValue();
    if (t.hostSync)
    {
        t.ppqStart = *ppq;
        t.ppqPerSample = bpm / 60.0 / currentSampleRate;
    }
    t.freeCycleSamples = (beats > 0.0 && bpmKnown) ? beats * 60.0 / bpm * currentSampleRate
                                                   : (double) pFreeMs->load() * 0.001 * currentSampleRate;

    engine.process (buffer.getArrayOfWritePointers(), numCh, numSamples, p, t);
}

juce::AudioProcessorEditor* SmoothHalfAudioProcessor::createEditor()
{
    return new SmoothHalfAudioProcessorEditor (*this);
}

void SmoothHalfAudioProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void SmoothHalfAudioProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SmoothHalfAudioProcessor();
}
