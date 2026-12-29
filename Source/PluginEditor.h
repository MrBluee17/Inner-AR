#pragma once
#include "PluginProcessor.h"

// Slider drawn over the matching control of the reference picture.
struct Control : public juce::Slider
{
    void paint (juce::Graphics& g) override
    {
        const float v = (float) valueToProportionOfLength (getValue());
        const auto b = getLocalBounds().toFloat();
        const juce::Colour amber (0xffffb84d), dark (0xff17100b);
        g.setColour (dark);
        if (isRotary())
        {
            g.fillEllipse (b);
            juce::Path arc;
            const float a = -2.4f + 4.8f * v, r = b.getWidth() / 2;
            arc.addCentredArc (r, r, r - 3, r - 3, 0, -2.4f, a, true);
            g.setColour (amber);
            g.strokePath (arc, juce::PathStrokeType (3));
            g.drawLine ({ b.getCentre(), b.getCentre().getPointOnCircumference (r * 0.65f, a) }, 2.5f);
        }
        else
        {
            g.fillRoundedRectangle (b, 4);
            g.setColour (amber);
            if (isHorizontal())
                g.fillEllipse (v * (b.getWidth() - b.getHeight()), 0, b.getHeight(), b.getHeight());
            else
                g.fillRect (2.0f, (1 - v) * (b.getHeight() - 8), b.getWidth() - 4, 8.0f);
        }
    }
};

class InnerAREditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit InnerAREditor (InnerARProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    void timerCallback() override { arpTab.setToggleState (processor.arpeggiatorEnabled(), juce::dontSendNotification); repaint(); }
    InnerARProcessor& processor;
    void select (int instrument);
    Control knobs[8], pitch, modWheel, arpRate;
    juce::ComboBox articulationBox;
    juce::TextButton instrumentsTab { "INSTRUMENTS" }, settingsTab { "SETTINGS" }, arpTab { "ARPEGGIATOR" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> articulationLink;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> arpRateLink;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> links[8];
    juce::String panel;
    juce::TextButton loadButton { "Cargar WAV" };
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Image reference;
    juce::MidiKeyboardComponent keyboard;
};
