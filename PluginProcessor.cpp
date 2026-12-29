#include "PluginProcessor.h"
#include "PluginEditor.h"

InnerARProcessor::InnerARProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "InnerAR", createLayout())
{
    formats.registerBasicFormats();
    for (auto& s : synths)
        for (int v = 0; v < 8; ++v)
            s.addVoice (new juce::SamplerVoice());
}

// One WAV per instrument, root note C4, repitched across the keyboard.
bool InnerARProcessor::loadSample (int i, const juce::File& file)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr)
        return false;

    juce::BigInteger notes;
    notes.setRange (0, 128, true);
    auto* sound = new juce::SamplerSound (file.getFileName(), *reader, notes, 60, 0.005, 0.3, 30.0);
    synths[i].clearSounds();
    synths[i].addSound (sound);
    state.state.setProperty ("sample" + juce::String (i), file.getFullPathName(), nullptr);
    return true;
}

juce::AudioProcessorValueTreeState::ParameterLayout InnerARProcessor::createLayout()
{
    return { std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "instrument", 1 }, "Instrument",
        juce::StringArray { "Sitar", "Tambura", "Swarmandal", "Dilruba", "Sarod",
                            "Tabla", "Pakhavaj", "Bansuri", "Shehnai" }, 0) };
}

void InnerARProcessor::prepareToPlay (double sampleRate, int)
{
    keyboardState.reset();
    for (auto& s : synths)
        s.setCurrentPlaybackSampleRate (sampleRate);
}

bool InnerARProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void InnerARProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    keyboardState.processNextMidiBuffer (midi, 0, buffer.getNumSamples(), true);

    const int current = currentInstrument();
    if (current != lastInstrument)
    {
        synths[lastInstrument].allNotesOff (0, true);
        lastInstrument = current;
    }

    const juce::MidiBuffer none;
    for (int i = 0; i < 9; ++i)
        synths[i].renderNextBlock (buffer, i == current ? midi : none, 0, buffer.getNumSamples());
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
            {
            state.replaceState (juce::ValueTree::fromXml (*xml));
            for (int i = 0; i < 9; ++i)
            {
                const juce::String path = state.state["sample" + juce::String (i)].toString();
                if (path.isNotEmpty())
                    loadSample (i, juce::File (path));
            }
        }
}

juce::AudioProcessorEditor* InnerARProcessor::createEditor() { return new InnerAREditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new InnerARProcessor(); }
