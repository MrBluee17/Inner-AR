#include "PluginEditor.h"
#include <BinaryData.h>

InnerAREditor::InnerAREditor (InnerARProcessor& p)
    : AudioProcessorEditor (p),
      reference (juce::ImageCache::getFromMemory (BinaryData::reference_png, BinaryData::reference_pngSize)),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    keyboard.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xffe8d9bd));
    keyboard.setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xff1d120c));
    keyboard.setAvailableRange (36, 96);
    addAndMakeVisible (keyboard);
    setResizable (true, true);
    setResizeLimits (768, 512, 1536, 1024);
    getConstrainer()->setFixedAspectRatio (1.5);
    setSize (1152, 768);
}

// Temporary background: stage 2 replaces it with real controls.
void InnerAREditor::paint (juce::Graphics& g)
{
    g.drawImage (reference, getLocalBounds().toFloat());
}

void InnerAREditor::resized()
{
    const float s = (float) getWidth() / 1536.0f;
    keyboard.setBounds (juce::Rectangle<float> (156 * s, 862 * s, 1352 * s, 140 * s).toNearestInt());
    keyboard.setKeyWidth ((float) keyboard.getWidth() / 36.0f);
}
