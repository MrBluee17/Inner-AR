#include "PluginProcessor.h"
#include "PluginEditor.h"

InnerARProcessor::InnerARProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "InnerAR", createLayout()) {}

juce::AudioProcessorValueTreeState::ParameterLayout InnerARProcessor::createLayout()
{
    return { std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "instrument", 1 }, "Instrument",
        juce::StringArray { "Sitar", "Tambura", "Swarmandal", "Dilruba", "Sarod",
                            "Tabla", "Pakhavaj", "Bansuri", "Shehnai" }, 0) };
}

void InnerARProcessor::prepareToPlay (double, int) { keyboardState.reset(); }

bool InnerARProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void InnerARProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear(); // Silence until the sample engine (stage 3) exists.
    keyboardState.processNextMidiBuffer (midi, 0, buffer.getNumSamples(), true);
}

void InnerARProcessor::getStateInformation (juce::MemoryBlock& data)
{
    if (auto xml = state.copyState().createXml())
        copyXmlToBinary (*xml, data);
}

void InnerARProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* InnerARProcessor::createEditor() { return new InnerAREditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new InnerARProcessor(); }
