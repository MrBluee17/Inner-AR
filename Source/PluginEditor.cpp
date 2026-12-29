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
    setLookAndFeel (&theme);
    addChildComponent (arpButton);
    arpButton.setClickingTogglesState (true);
    arpButton.setToggleState (p.arpeggiatorEnabled(), juce::dontSendNotification);
    arpButton.onClick = [this] { processor.state.getParameter ("arpEnabled")->setValueNotifyingHost (arpButton.getToggleState() ? 1.0f : 0.0f); };
    addAndMakeVisible (articulationBox);
    articulationBox.onChange = [this]
    {
        auto* param = processor.state.getParameter ("articulation");
        if (articulationBox.getSelectedId() > 0)
            param->setValueNotifyingHost (param->convertTo0to1 ((float) (articulationBox.getSelectedId() - 1)));
    };
    arpRate.setSliderStyle (juce::Slider::LinearHorizontal);
    arpRate.setTextBoxStyle (juce::Slider::TextBoxRight, false, 42, 18);
    arpRate.setRange (1.0, 12.0, 0.5);
    arpRateLink = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.state, "arpRate", arpRate);
    addChildComponent (arpRate);

    startTimerHz (15);
    setResizable (true, true);
    setResizeLimits (768, 512, 1536, 1024);
    getConstrainer()->setFixedAspectRatio (1.5);
    setSize (1152, 768);
    timerCallback();
}

void InnerAREditor::timerCallback()
{
    const int i = processor.currentInstrument();
    if (i != shownInstrument)
    {
        shownInstrument = i;
        // { articulation index, name } available for each instrument
        using List = std::vector<std::pair<int, const char*>>;
        const List drums { { 0, "Open" }, { 1, "Resonant" }, { 2, "Muted" }, { 3, "Bass Bend" } };
        const List winds { { 0, "Sustain" }, { 1, "Legato" }, { 2, "Hollow" }, { 3, "Vibrato" } };
        const List lists[9] = {
            { { 0, "Sustain" }, { 1, "Drone" }, { 2, "Chikari" }, { 3, "Meend" } },
            { { 0, "Drone" } }, { { 0, "Pluck" } }, { { 0, "Sustain" }, { 1, "Legato" } },
            { { 0, "Pluck" }, { 3, "Meend" } }, drums, drums, winds,
            { { 0, "Sustain" }, { 1, "Legato" }, { 3, "Vibrato" } } };
        articulationBox.clear (juce::dontSendNotification);
        for (auto& item : lists[i])
            articulationBox.addItem (item.second, item.first + 1);
        const int chosen = juce::roundToInt (processor.value ("articulation")) + 1;
        if (articulationBox.indexOfItemId (chosen) >= 0)
            articulationBox.setSelectedId (chosen, juce::dontSendNotification);
        else
            articulationBox.setSelectedId (1, juce::sendNotificationSync);
    }
    arpButton.setToggleState (processor.arpeggiatorEnabled(), juce::dontSendNotification);
    arpButton.setVisible (panel == "ARP");
    arpRate.setVisible (panel == "ARP");
    repaint();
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

    // Keep the original tab artwork and only move its glow.
    static const juce::Rectangle<float> tabs[5] = { { 435, 92, 172, 39 }, { 613, 92, 140, 39 }, { 758, 92, 146, 39 },
                                                    { 909, 92, 154, 39 }, { 1069, 92, 153, 39 } };
    const int tab = panel == "SETTINGS" ? 1 : panel.startsWith ("EFFECTS") ? 2 : panel == "ARP" ? 3 : panel.startsWith ("MICRO") ? 4 : 0;
    if (tab != 0)
    {
        g.setColour (dark.withAlpha (0.55f));
        g.fillRoundedRectangle (tabs[0].expanded (4), 12);
        g.setColour (amber.withAlpha (0.3f));
        g.drawRoundedRectangle (tabs[tab].expanded (3), 14, 5);
        g.setColour (amber);
        g.drawRoundedRectangle (tabs[tab], 12, 2);
    }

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
        g.drawFittedText (panel == "ARP" ? juce::String ("ARPEGGIATOR\n\n\n\n\n") : panel == "SETTINGS" ? "SETTINGS\n\nDynamics: nivel general. Reverb y Delay: espacio y repeticiones.\nTone: filtro. Brightness: contenido armónico. Resonance: sustain/resonancia.\nSpace: tamaño de sala. Expression: nivel expresivo.\nArticulation: cambia el método de ejecución del instrumento seleccionado." : panel, 330, 240, 790, 260, juce::Justification::centred, 6);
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
    else if (in (435, 92, 172, 40)) panel.clear();
    else if (in (612, 92, 140, 40)) panel = "SETTINGS";
    else if (in (758, 92, 145, 40)) panel = "EFFECTS\n\nUsa las perillas de abajo: Reverb, Delay, Tone y Space.";
    else if (in (910, 92, 153, 40)) panel = "ARP";
    else if (in (1070, 92, 152, 40)) panel = "MICROTUNING\n\nTodavia no disponible.";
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
        panel = "Estado del instrumento\n\nEl motor sintetizado funciona sin WAV externos.\n";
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
    auto box = [s] (float x, float y, float w, float h) { return (juce::Rectangle<float> (x, y, w, h) * s).toNearestInt(); };
    articulationBox.setBounds (box (83, 731, 277, 35));
    arpButton.setBounds (box (600, 320, 250, 46));
    arpRate.setBounds (box (550, 410, 350, 30));
    auto place = [s] (juce::Component& comp, juce::Rectangle<float> r) { comp.setBounds ((r * s).toNearestInt()); };
    for (int i = 0; i < 8; ++i)
        place (knobs[i], spots[i]);
    place (pitch, { 44, 894, 30, 98 });
    place (modWheel, { 100, 894, 30, 98 });
    keyboard.setKeyWidth ((float) keyboard.getWidth() / 36.0f);
}
