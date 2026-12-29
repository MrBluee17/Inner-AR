#pragma once
#include "PluginProcessor.h"

class InnerAREditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit InnerAREditor (InnerARProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    void timerCallback() override { repaint(); }
    InnerARProcessor& processor;
    juce::TextButton loadButton { "Cargar WAV" };
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Image reference;
    juce::MidiKeyboardComponent keyboard;
};
