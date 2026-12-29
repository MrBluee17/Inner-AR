#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

class InnerARProcessor : public juce::AudioProcessor
{
public:
    InnerARProcessor();

    void prepareToPlay (double sampleRate, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Inner AR"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    bool loadSample (int instrument, const juce::File&);
    bool hasSample (int i) const
    {
        return i >= 0 && i < 9 && state.state.getProperty ("sample" + juce::String (i)).toString().isNotEmpty();
    }
    // AudioParameterChoice stores a normalized value (0..1), not its choice index.
    int currentInstrument() const
    {
        const float normalized = state.getRawParameterValue ("instrument")->load();
        return juce::jlimit (0, 8, juce::roundToInt (normalized * 8.0f));
    }

    std::atomic<int> uiPitch { 8192 }, uiMod { 0 };
    bool arpeggiatorEnabled() const { return state.getRawParameterValue ("arpEnabled")->load() > 0.5f; }
    float value (const char* id) const { return state.getRawParameterValue (id)->load(); }
    juce::MidiKeyboardState keyboardState;
    juce::AudioProcessorValueTreeState state;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioFormatManager formats;
    juce::Synthesiser synths[9];
    int lastInstrument = 0, sentPitch = 8192, sentMod = 0, delayPos = 0;
    bool arpHeld[128] {};
    float arpVelocity[128] {};
    int arpCountdown = 0, arpCurrentNote = -1, arpCursor = 0;
    juce::MidiBuffer arpMidi;
    juce::Reverb reverb;
    juce::AudioBuffer<float> delayLine;
    float toneState[2] {};
};
