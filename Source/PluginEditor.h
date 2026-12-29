#pragma once
#include "PluginProcessor.h"

static const juce::Colour amber (0xffe8a34a), ivory (0xffeee0c4), dark (0xff17100b), bronze (0xff6e4a2a);

struct Control : public juce::Slider
{
    void paint (juce::Graphics& g) override
    {
        const float v = (float) valueToProportionOfLength (getValue());
        const auto b = getLocalBounds().toFloat();
        if (isRotary())
        {
            const auto c = b.getCentre();
            const float r = b.getWidth() / 2, a = -2.4f + 4.8f * v;
            g.setColour (dark);
            g.fillEllipse (b);
            juce::Path track, arc;
            track.addCentredArc (c.x, c.y, r - 3, r - 3, 0, -2.4f, 2.4f, true);
            arc.addCentredArc (c.x, c.y, r - 3, r - 3, 0, -2.4f, a, true);
            g.setColour (bronze.withAlpha (0.5f));
            g.strokePath (track, juce::PathStrokeType (3));
            g.setColour (amber.withAlpha (0.25f));
            g.strokePath (arc, juce::PathStrokeType (6));
            g.setColour (amber);
            g.strokePath (arc, juce::PathStrokeType (2.5f));
            const auto cap = b.reduced (r * 0.24f);
            g.setGradientFill ({ juce::Colour (0xff4a3426), c.x, cap.getY(), juce::Colour (0xff0d0806), c.x, cap.getBottom(), false });
            g.fillEllipse (cap);
            g.setColour (bronze);
            g.drawEllipse (cap, 1.2f);
            g.setColour (ivory);
            g.drawLine ({ c.getPointOnCircumference (r * 0.3f, a), c.getPointOnCircumference (r * 0.68f, a) }, 2.0f);
        }
        else if (isHorizontal())
        {
            const float h = b.getHeight(), x = v * (b.getWidth() - h);
            g.setColour (dark);
            g.fillRect (b);
            g.setColour (bronze.darker());
            g.fillRoundedRectangle (0, h / 2 - 3, b.getWidth(), 6, 3);
            g.setColour (amber);
            g.fillRoundedRectangle (0, h / 2 - 3, x + h / 2, 6, 3);
            g.setGradientFill ({ ivory, x, 0, bronze, x + h, h, true });
            g.fillEllipse (x + 2, 2, h - 4, h - 4);
        }
        else
        {
            g.setGradientFill ({ juce::Colours::black, 0, 0, juce::Colour (0xff3a2a20), 0, b.getCentreY(), false });
            g.fillRoundedRectangle (b, 8);
            g.setColour (bronze);
            for (float y = 8; y < b.getHeight() - 6; y += 7)
                g.drawHorizontalLine ((int) y, 5, b.getWidth() - 5);
            g.setColour (amber);
            g.fillRoundedRectangle (3, (1 - v) * (b.getHeight() - 12) + 3, b.getWidth() - 6, 6, 3);
        }
    }
};

struct Theme : public juce::LookAndFeel_V4
{
    Theme()
    {
        setColour (juce::ComboBox::backgroundColourId, dark);
        setColour (juce::ComboBox::outlineColourId, bronze);
        setColour (juce::ComboBox::textColourId, ivory);
        setColour (juce::ComboBox::arrowColourId, amber);
        setColour (juce::PopupMenu::backgroundColourId, dark);
        setColour (juce::PopupMenu::textColourId, ivory);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, bronze);
        setColour (juce::TextButton::buttonColourId, dark);
        setColour (juce::TextButton::buttonOnColourId, bronze);
        setColour (juce::TextButton::textColourOffId, ivory);
        setColour (juce::ComboBox::focusedOutlineColourId, amber);
        setColour (juce::Slider::textBoxTextColourId, ivory);
        setColour (juce::Slider::textBoxOutlineColourId, bronze);
    }
};

class InnerAREditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    ~InnerAREditor() override { setLookAndFeel (nullptr); }
    explicit InnerAREditor (InnerARProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    Theme theme;
    void timerCallback() override;
    int shownInstrument = -1;
    InnerARProcessor& processor;
    void select (int instrument);
    Control knobs[8], pitch, modWheel, arpRate;
    juce::ComboBox articulationBox;
    juce::TextButton arpButton { "Arpeggiator ON / OFF" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> arpRateLink;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> links[8];
    juce::String panel;
    juce::Image reference;
    juce::MidiKeyboardComponent keyboard;
};
