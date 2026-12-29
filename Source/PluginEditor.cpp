#include "PluginEditor.h"
#include <BinaryData.h>

static const char* ids[8] = { "dynamics", "reverb", "delay", "tone", "brightness", "resonance", "space", "expression" };
static const juce::Rectangle<float> spots[8] = {
    { 470, 731, 72, 72 }, { 710, 731, 72, 72 }, { 947, 731, 72, 72 }, { 1148, 739, 48, 48 },
    { 1237, 739, 48, 48 }, { 1336, 739, 48, 48 }, { 1427, 739, 48, 48 }, { 88, 803, 265, 22 } };

InnerAREditor::InnerAREditor (InnerARProcessor& p)
    : AudioProcessorEditor (p), processor (p),
      reference (juce::ImageCache::getFromMemory (BinaryData::reference_png, BinaryData::reference_pngSize)),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    keyboard.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xffe8d9bd));
    keyboard.setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xff1d120c));
    keyboard.setAvailableRange (36, 96);
    addAndMakeVisible (keyboard);
    for (int i = 0; i < 8; ++i)
    {
        knobs[i].setSliderStyle (i == 7 ? juce::Slider::LinearHorizontal : juce::Slider::RotaryVerticalDrag);
        knobs[i].setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        links[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.state, ids[i], knobs[i]);
        addAndMakeVisible (knobs[i]);
    }
    for (auto* w : { &pitch, &modWheel })
    {
        w->setSliderStyle (juce::Slider::LinearVertical);
        w->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        addAndMakeVisible (*w);
    }
    pitch.setRange (0, 16383, 1);
    pitch.setValue (8192);
    pitch.onValueChange = [this] { processor.uiPitch = (int) pitch.getValue(); };
    pitch.onDragEnd = [this] { pitch.setValue (8192); };
    modWheel.setRange (0, 127, 1);
    modWheel.onValueChange = [this] { processor.uiMod = (int) modWheel.getValue(); };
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
    g.drawText (juce::String (names[current]) + "",
                567, 28, 343, 34, juce::Justification::centred);

    const int percent[2] = { (int) (processor.value ("reverb") * 100), (int) (processor.value ("delay") * 100) };
    const juce::String texts[3] = { juce::String (processor.value ("dynamics"), 1) + " dB",
                                    juce::String (percent[0]) + "%", juce::String (percent[1]) + "%" };
    for (int i = 0; i < 3; ++i)
    {
        const juce::Rectangle<int> box ((int) spots[i].getX(), 810, 72, 22);
        g.setColour (dark);
        g.fillRect (box);
        g.setColour (amber);
        g.drawText (texts[i], box, juce::Justification::centred);
    }

    if (panel.isNotEmpty())
    {
        g.setColour (dark.withAlpha (0.93f));
        g.fillRoundedRectangle (300, 220, 850, 300, 16);
        g.setColour (amber);
        g.drawFittedText (panel, 330, 240, 790, 260, juce::Justification::centred, 6);
    }
}

void InnerAREditor::mouseUp (const juce::MouseEvent& e)
{
    const auto point = e.position * (1536.0f / (float) getWidth());
    const int current = processor.currentInstrument();
    for (int i = 0; i < 9; ++i)
        if (row (i).contains (point) || (panel.isEmpty() && i != 0 && pictures[i].contains (point)))
            return select (i);

    auto in = [point] (float x, float y, float w, float h) { return juce::Rectangle<float> (x, y, w, h).contains (point); };
    const juce::String soon = "Esta funcion aun no esta implementada en esta version.";
    if (in (505, 25, 60, 40)) select ((current + 8) % 9);
    else if (in (905, 25, 60, 40)) select ((current + 1) % 9);
    else if (in (435, 92, 172, 40)) panel = {};
    else if (in (612, 92, 140, 40))
        panel = "Ajustes\n\nLos controles inferiores ya son interactivos:\nDynamics: nivel de salida.\nReverb y Delay: cantidad de efecto.\nTone: filtro general.\nBrightness: brillo de los instrumentos.\nResonance: resonancia y sustain.\nSpace: tamaño del espacio/reverb.\nExpression: expresividad y nivel.";
    else if (in (758, 92, 145, 40)) panel = "Efectos\n\nUsa las perillas de abajo: Reverb, Delay, Tone y Space.";
    else if (in (910, 92, 153, 40)) panel = "Arpegiador\n\n" + soon;
    else if (in (1070, 92, 152, 40)) panel = "Microtonos\n\n" + soon;
    else if (in (1008, 25, 44, 40)) panel = "Guardar presets\n\n" + soon + "\nTu programa de musica si guarda las perillas.";
    else if (in (1074, 25, 44, 40))
    {
        for (auto* id : ids)
        {
            auto* param = processor.state.getParameter (id);
            param->setValueNotifyingHost (param->getDefaultValue());
        }
    }
    else if (in (1150, 25, 44, 40))
        panel = "Estado del instrumento\n\nEl motor sintetizado funciona sin WAV externos.\nPuedes cargar un WAV adicional para el instrumento seleccionado con el boton Cargar WAV.";
    else if (in (1222, 25, 44, 40)) panel = "Inner AR - Inner Instruments\nSonidos sintetizados, version de prueba.";
    else panel = {};
    repaint();
}

void InnerAREditor::select (int i)
{
    auto* param = processor.state.getParameter ("instrument");
    param->beginChangeGesture();
    param->setValueNotifyingHost (param->convertTo0to1 ((float) i));
    param->endChangeGesture();
    repaint();
}

void InnerAREditor::resized()
{
    const float s = (float) getWidth() / 1536.0f;
    keyboard.setBounds (juce::Rectangle<float> (156 * s, 862 * s, 1352 * s, 140 * s).toNearestInt());
    loadButton.setBounds (juce::Rectangle<float> (1340 * s, 115 * s, 170 * s, 40 * s).toNearestInt());
    auto place = [s] (juce::Component& comp, juce::Rectangle<float> r) { comp.setBounds ((r * s).toNearestInt()); };
    for (int i = 0; i < 8; ++i)
        place (knobs[i], spots[i]);
    place (pitch, { 44, 894, 30, 98 });
    place (modWheel, { 100, 894, 30, 98 });
    keyboard.setKeyWidth ((float) keyboard.getWidth() / 36.0f);
}
