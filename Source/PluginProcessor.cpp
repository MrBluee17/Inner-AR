#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Instruments/Voice.h"

InnerARProcessor::InnerARProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "InnerAR", createLayout())
{
    formats.registerBasicFormats();
    for (int i = 0; i < 9; ++i)
    {
        // Sampler voices handle optional WAVs; ModelVoice always provides a
        // built-in synthesized instrument, so the plugin works immediately.
        for (int v = 0; v < 8; ++v)
        {
            synths[i].addVoice (new juce::SamplerVoice());
            synths[i].addVoice (new ModelVoice (i, state.getRawParameterValue ("brightness"),
                                                state.getRawParameterValue ("resonance"),
                                                state.getRawParameterValue ("articulation")));
        }
        synths[i].addSound (new ModelSound());
        synths[i].setNoteStealingEnabled (true);
        synths[i].setMinimumRenderingSubdivisionSize (32, true);
    }
}

// One WAV per instrument, root note C4, repitched across the keyboard.
bool InnerARProcessor::loadSample (int i, const juce::File& file)
{
    if (i < 0 || i >= 9 || ! file.existsAsFile())
        return false;

    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr)
        return false;

    juce::BigInteger notes;
    notes.setRange (0, 128, true);
    auto* sound = new juce::SamplerSound (file.getFileName(), *reader, notes, 60, 0.005, 0.3, 30.0);

    // Sound lists are read by the audio thread. Briefly suspend processing
    // while replacing the sound list, then restore the built-in synth sound.
    suspendProcessing (true);
    synths[i].allNotesOff (0, false);
    synths[i].clearSounds();
    synths[i].addSound (sound);
    synths[i].addSound (new ModelSound());
    state.state.setProperty ("sample" + juce::String (i), file.getFullPathName(), nullptr);
    suspendProcessing (false);
    return true;
}

juce::AudioProcessorValueTreeState::ParameterLayout InnerARProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    auto add = [&layout] (const char* id, float lo, float hi, float def)
    {
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, id,
                                                                 juce::NormalisableRange<float> (lo, hi), def));
    };
    add ("dynamics", -24, 12, 0);
    add ("reverb", 0, 1, 0.4f);
    add ("delay", 0, 1, 0.2f);
    for (auto* id : { "tone", "brightness", "resonance", "space" })
        add (id, 0, 1, 0.5f);
    add ("expression", 0, 1, 0.8f);
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "articulation", 1 }, "Articulation",
        juce::StringArray { "Natural / Pluck", "Drone / Sustain", "Chikari / Tremolo", "Meend / Bend" }, 0));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "arpEnabled", 1 }, "Arpeggiator", false));
    add ("arpRate", 1.0f, 12.0f, 4.0f);
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "instrument", 1 }, "Instrument",
        juce::StringArray { "Sitar", "Tambura", "Swarmandal", "Dilruba", "Sarod",
                            "Tabla", "Pakhavaj", "Bansuri", "Shehnai" }, 0));
    return layout;
}

void InnerARProcessor::prepareToPlay (double sampleRate, int)
{
    keyboardState.reset();
    for (auto& s : synths)
        s.setCurrentPlaybackSampleRate (sampleRate);
    reverb.setSampleRate (sampleRate);
    delayLine.setSize (2, (int) (sampleRate * 0.375));
    delayLine.clear();
    delayPos = 0;
}

bool InnerARProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void InnerARProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    if (buffer.getNumChannels() < 2 || buffer.getNumSamples() == 0)
        return;
    keyboardState.processNextMidiBuffer (midi, 0, buffer.getNumSamples(), true);

    if (uiPitch != sentPitch)
        midi.addEvent (juce::MidiMessage::pitchWheel (1, sentPitch = uiPitch), 0);
    if (uiMod != sentMod)
        midi.addEvent (juce::MidiMessage::controllerEvent (1, 1, sentMod = uiMod), 0);

    // Optional MIDI arpeggiator: capture held notes and emit a clocked up pattern.
    if (arpeggiatorEnabled())
    {
        for (const auto metadata : midi)
        {
            const auto msg = metadata.getMessage();
            if (msg.isNoteOn()) { const int n = msg.getNoteNumber(); arpHeld[n] = true; arpVelocity[n] = msg.getFloatVelocity(); }
            else if (msg.isNoteOff()) arpHeld[msg.getNoteNumber()] = false;
        }
        midi.clear();
        arpMidi.clear();
        const int period = juce::jmax (1, (int) (getSampleRate() / juce::jmax (1.0f, value ("arpRate"))));
        if (arpCurrentNote >= 0) { arpMidi.addEvent (juce::MidiMessage::noteOff (1, arpCurrentNote), 0); arpCurrentNote = -1; }
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            if (--arpCountdown <= 0)
            {
                int count = 0;
                for (bool h : arpHeld) if (h) ++count;
                if (count > 0)
                {
                    int wanted = arpCursor % count, selected = -1;
                    for (int n = 0; n < 128; ++n) if (arpHeld[n] && wanted-- == 0) { selected = n; break; }
                    if (selected >= 0)
                    {
                        arpCurrentNote = selected;
                        arpMidi.addEvent (juce::MidiMessage::noteOn (1, selected, arpVelocity[selected]), sample);
                        ++arpCursor;
                    }
                }
                arpCountdown = period;
            }
        }
        midi.swapWith (arpMidi);
    }
    else
    {
        if (arpCurrentNote >= 0) midi.addEvent (juce::MidiMessage::noteOff (1, arpCurrentNote), 0);
        for (int n = 0; n < 128; ++n) arpHeld[n] = false;
        arpCurrentNote = -1; arpCursor = 0;
    }

    const int current = currentInstrument();
    if (current != lastInstrument)
    {
        synths[lastInstrument].allNotesOff (0, true);
        lastInstrument = current;
    }

    const juce::MidiBuffer none;
    for (int i = 0; i < 9; ++i)
        synths[i].renderNextBlock (buffer, i == current ? midi : none, 0, buffer.getNumSamples());

    const int num = buffer.getNumSamples();
    const float tone = 0.08f + 0.92f * value ("tone") * value ("tone") * 2.0f;
    const float wet = value ("delay");
    int p = delayPos;
    for (int c = 0; c < 2; ++c)
    {
        auto* d = buffer.getWritePointer (c);
        auto* line = delayLine.getWritePointer (c);
        p = delayPos;
        for (int i = 0; i < num; ++i)
        {
            toneState[c] += juce::jmin (1.0f, tone) * (d[i] - toneState[c]);
            const float echo = line[p];
            line[p] = toneState[c] + echo * 0.35f;
            d[i] = toneState[c] + echo * wet;
            p = (p + 1) % delayLine.getNumSamples();
        }
    }
    delayPos = p;

    juce::Reverb::Parameters r;
    r.wetLevel = value ("reverb") * 0.4f;
    r.dryLevel = 0.7f;
    r.roomSize = 0.4f + 0.5f * value ("space");
    r.width = value ("space");
    reverb.setParameters (r);
    reverb.processStereo (buffer.getWritePointer (0), buffer.getWritePointer (1), num);
    buffer.applyGain (juce::Decibels::decibelsToGain (value ("dynamics")) * value ("expression"));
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
