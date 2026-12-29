#include "PluginEditor.h"
#include <BinaryData.h>

InnerAREditor::InnerAREditor (InnerARProcessor& p)
    : AudioProcessorEditor (p), processor (p),
      reference (juce::ImageCache::getFromMemory (BinaryData::reference_png, BinaryData::reference_pngSize)),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    keyboard.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xffe8d9bd));
    keyboard.setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xff1d120c));
    keyboard.setAvailableRange (36, 96);
    addAndMakeVisible (keyboard);
    addAndMakeVisible (loadButton);
    loadButton.onClick = [this]
    {
        const int i = processor.currentInstrument();
        chooser = std::make_unique<juce::FileChooser> ("Elige una grabacion", juce::File(), "*.wav");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this, i] (const juce::FileChooser& fc)
        {
            if (fc.getResult().existsAsFile())
                processor.loadSample (i, fc.getResult());
        });
    };
    startTimerHz (15);
    setResizable (true, true);
    setResizeLimits (768, 512, 1536, 1024);
    getConstrainer()->setFixedAspectRatio (1.5);
    setSize (1152, 768);
}

// Instrument pictures and list rows, in reference-image pixels (1536 x 1024).
static const juce::Rectangle<float> pictures[9] = {
    { 570, 170, 540, 320 }, { 240, 90, 140, 380 }, { 45, 390, 430, 210 },
    { 435, 185, 130, 370 }, { 830, 285, 330, 260 }, { 560, 465, 260, 165 },
    { 885, 450, 285, 160 }, { 770, 590, 335, 70 }, { 1172, 210, 90, 405 } };
static const float rowY[9] = { 208, 261, 312, 362, 412, 462, 512, 562, 611 };
static juce::Rectangle<float> row (int i) { return { 1294, rowY[i] - 25, 224, 50 }; }
static const char* names[9] = { "Sitar", "Tambura", "Swarmandal", "Dilruba", "Sarod",
                                "Tabla", "Pakhavaj", "Bansuri", "Shehnai" };

void InnerAREditor::paint (juce::Graphics& g)
{
    g.drawImage (reference, getLocalBounds().toFloat());
    g.addTransform (juce::AffineTransform::scale ((float) getWidth() / 1536.0f));
    const int current = processor.currentInstrument();
    const juce::Colour amber (0xffffb84d), dark (0xff17100b);

    if (current != 0) // hide the highlight painted into the image
    {
        g.setColour (dark.withAlpha (0.55f));
        g.fillRoundedRectangle (row (0).expanded (4), 10);
        g.setColour (dark);
        g.fillEllipse (1486, 196, 24, 24);

        const auto area = pictures[current];
        juce::ColourGradient glow (amber.withAlpha (0.4f), area.getCentre(),
                                   amber.withAlpha (0.0f), area.getTopLeft(), true);
        g.setGradientFill (glow);
        g.fillEllipse (area);
    }

    g.setColour (amber);
    g.drawRoundedRectangle (row (current), 10, 2);
    g.fillEllipse (1491, rowY[current] - 7, 14, 14);

    g.setColour (dark);
    g.fillRect (567, 28, 343, 34);
    g.setColour (juce::Colour (0xffeee0c4));
    g.setFont (20.0f);
    g.drawText (juce::String (names[current]) + (processor.hasSample (current) ? "" : " - sin grabacion"),
                567, 28, 343, 34, juce::Justification::centred);
}

void InnerAREditor::mouseUp (const juce::MouseEvent& e)
{
    const auto point = e.position * (1536.0f / (float) getWidth());
    for (int i = 0; i < 9; ++i)
        if (row (i).contains (point))
        {
            auto* param = processor.state.getParameter ("instrument");
            param->beginChangeGesture();
            param->setValueNotifyingHost (param->convertTo0to1 ((float) i));
            param->endChangeGesture();
            repaint();
        }
}

void InnerAREditor::resized()
{
    const float s = (float) getWidth() / 1536.0f;
    keyboard.setBounds (juce::Rectangle<float> (156 * s, 862 * s, 1352 * s, 140 * s).toNearestInt());
    loadButton.setBounds (juce::Rectangle<float> (1340 * s, 115 * s, 170 * s, 40 * s).toNearestInt());
    keyboard.setKeyWidth ((float) keyboard.getWidth() / 36.0f);
}
