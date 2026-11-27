#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Params.h"

namespace p = kuzko::params;

juce::AudioProcessorValueTreeState::ParameterLayout KuzkoLunaAudioProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    using Float  = juce::AudioParameterFloat;
    using Attr   = juce::AudioParameterFloatAttributes;
    using Range  = juce::NormalisableRange<float>;
    auto id = [] (const char* s) { return juce::ParameterID { s, 1 }; };

    layout.add (std::make_unique<Float> (id (p::distance), "Distance / Filter",
                                         Range (0.0f, 100.0f, 0.1f), 50.0f, Attr().withLabel ("%")));
    layout.add (std::make_unique<Float> (id (p::pitch), "Pitch Shift / Detune",
                                         Range (-12.0f, 0.0f, 0.01f), -0.5f, Attr().withLabel (" st")));

    layout.add (std::make_unique<juce::AudioParameterBool> (id (p::delaySync), "Delay Sync", true));
    layout.add (std::make_unique<juce::AudioParameterChoice> (id (p::delayDiv), "Delay Note Division",
                                                              p::delayDivisionNames(), 2));
    layout.add (std::make_unique<Float> (id (p::delayMs), "Delay Time",
                                         Range (50.0f, 1500.0f, 1.0f, 0.5f), 450.0f, Attr().withLabel (" ms")));
    layout.add (std::make_unique<Float> (id (p::feedback), "Delay Feedback",
                                         Range (0.0f, 90.0f, 0.1f), 45.0f, Attr().withLabel ("%")));

    layout.add (std::make_unique<juce::AudioParameterBool> (id (p::reverbSync), "Reverb Sync", true));
    layout.add (std::make_unique<juce::AudioParameterChoice> (id (p::reverbBars), "Reverb Bars",
                                                              p::reverbBarNames(), 1));
    layout.add (std::make_unique<Float> (id (p::reverbDecay), "Reverb Decay",
                                         Range (2.0f, 20.0f, 0.1f, 0.7f), 8.0f, Attr().withLabel (" s")));
    layout.add (std::make_unique<Float> (id (p::shimmer), "Shimmer Depth",
                                         Range (0.0f, 100.0f, 0.1f), 40.0f, Attr().withLabel ("%")));

    layout.add (std::make_unique<Float> (id (p::ducking), "Ducking",
                                         Range (0.0f, 24.0f, 0.1f), 8.0f, Attr().withLabel (" dB")));
    layout.add (std::make_unique<Float> (id (p::mix), "Dry/Wet",
                                         Range (0.0f, 100.0f, 0.1f), 65.0f, Attr().withLabel ("%")));
    return layout;
}

KuzkoLunaAudioProcessor::KuzkoLunaAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
}

void KuzkoLunaAudioProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
}

bool KuzkoLunaAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void KuzkoLunaAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    if (buffer.getNumChannels() < 2)
        return;

    // --- Tempo / signature depuis le DAW (repli : dernier BPM connu, 120 par défaut) ---
    int numerator = 4, denominator = 4;
    if (auto* head = getPlayHead())
    {
        if (auto pos = head->getPosition())
        {
            if (auto bpm = pos->getBpm())
                if (*bpm >= 20.0 && *bpm <= 999.0)
                    lastBpm = *bpm;
            if (auto ts = pos->getTimeSignature())
            {
                numerator = ts->numerator;
                denominator = ts->denominator;
            }
        }
    }
    const double beatSec    = 60.0 / lastBpm;
    const double beatsPerBar = juce::jmax (1.0, numerator * 4.0 / (double) juce::jmax (1, denominator));

    // --- Delay : durée musicale ou ms libres ---
    double delaySec;
    if (load (p::delaySync) > 0.5f)
    {
        const int idx = juce::jlimit (0, 6, (int) load (p::delayDiv));
        double beats = p::delayDivisionBeats[idx];
        if (beats < 0.0)
            beats = beatsPerBar;
        delaySec = beats * beatSec;
    }
    else
    {
        delaySec = load (p::delayMs) * 0.001;
    }

    // --- Reverb : N mesures ou secondes libres ---
    double decaySec;
    if (load (p::reverbSync) > 0.5f)
    {
        const int idx = juce::jlimit (0, 3, (int) load (p::reverbBars));
        decaySec = p::reverbBarCounts[idx] * beatsPerBar * beatSec;
    }
    else
    {
        decaySec = load (p::reverbDecay);
    }

    kuzko::LunaParams lp;
    lp.distance01 = load (p::distance) * 0.01f;
    lp.semitones  = load (p::pitch);
    lp.delaySec   = (float) juce::jlimit (0.02, 5.5, delaySec);
    lp.feedback01 = load (p::feedback) * 0.01f;
    lp.decaySec   = (float) juce::jlimit (0.5, 40.0, decaySec);
    lp.shimmer01  = load (p::shimmer) * 0.01f;
    lp.duckDb     = load (p::ducking);
    lp.mix01      = load (p::mix) * 0.01f;

    engine.setParams (lp);
    engine.process (buffer.getWritePointer (0), buffer.getWritePointer (1), buffer.getNumSamples());
}

juce::AudioProcessorEditor* KuzkoLunaAudioProcessor::createEditor()
{
    return new KuzkoLunaAudioProcessorEditor (*this);
}

void KuzkoLunaAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void KuzkoLunaAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new KuzkoLunaAudioProcessor();
}
