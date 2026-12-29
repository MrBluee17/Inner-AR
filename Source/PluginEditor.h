#pragma once
#include "PluginProcessor.h"

class InnerAREditor : public juce::AudioProcessorEditor
{
public:
    explicit InnerAREditor (InnerARProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::Image reference;
    juce::MidiKeyboardComponent keyboard;
};
