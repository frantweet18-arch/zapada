#include "TransportBar.h"
#include "engine/Text.h"

namespace zapada
{
TransportBar::TransportBar (Session& s)
    : session (s)
{
    logo.setFont (juce::FontOptions (26.0f, juce::Font::bold));
    logo.setColour (juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible (logo);

    for (auto* b : { &loopMode, &proMode })
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (7);
        addAndMakeVisible (b);
    }

    loopMode.setToggleState (true, juce::dontSendNotification);
    loopMode.onClick = [this] { setMode (AppMode::loop, true); };
    proMode.onClick  = [this] { setMode (AppMode::pro, true); };
    loopMode.setTooltip (u8"Armá un tema rápido con loops"_s);
    proMode.setTooltip ("Pistas, mezclador y efectos");

    for (auto* b : { &rewind, &stopB, &playB, &recB })
        addAndMakeVisible (b);

    rewind.onClick = [this] { session.rewind(); };
    stopB.onClick  = [this] { session.stop(); if (onStopPressed) onStopPressed(); };
    playB.onClick  = [this] { session.togglePlay(); };
    recB.onClick   = [this] { session.toggleRecord(); };
    playB.setTooltip ("Reproducir / pausar (barra espaciadora)");
    recB.setTooltip (u8"Grabar lo que tocás en las pistas armadas"_s);

    position.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 22.0f, juce::Font::bold));
    position.setJustificationType (juce::Justification::centred);
    position.setColour (juce::Label::backgroundColourId, theme::panel);
    position.setText ("1 . 1", juce::dontSendNotification);
    addAndMakeVisible (position);

    tempo.setSliderStyle (juce::Slider::IncDecButtons);
    tempo.setRange (30.0, 300.0, 1.0);
    tempo.setValue (session.getTempo(), juce::dontSendNotification);
    tempo.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 56, 30);
    tempo.setIncDecButtonsMode (juce::Slider::incDecButtonsNotDraggable);
    tempo.onValueChange = [this] { session.setTempo (tempo.getValue()); };
    addAndMakeVisible (tempo);

    tempoLabel.setColour (juce::Label::textColourId, theme::dim);
    addAndMakeVisible (tempoLabel);

    metronome.setClickingTogglesState (true);
    metronome.onClick = [this] { session.setMetronome (metronome.getToggleState()); };
    metronome.setTooltip (u8"Metrónomo"_s);
    addAndMakeVisible (metronome);

    countIn.setClickingTogglesState (true);
    countIn.onClick = [this] { session.setCountIn (countIn.getToggleState()); };
    countIn.setTooltip (u8"Un compás de cuenta antes de grabar"_s);
    addAndMakeVisible (countIn);

    loopB.setClickingTogglesState (true);
    loopB.onClick = [this] { session.setLooping (loopB.getToggleState()); };
    loopB.setTooltip ("Repetir la zona marcada en la regla (modo Pro)");
    addAndMakeVisible (loopB);

    quantise.addItem ("Sin cuantizar", 1);
    quantise.addItem ("Corcheas", 2);
    quantise.addItem ("Semicorcheas", 3);
    quantise.addItem ("Negras", 4);
    quantise.setSelectedId (1, juce::dontSendNotification);
    quantise.onChange = [this]
    {
        static const double beats[] = { 0.0, 0.0, 0.5, 0.25, 1.0 };
        session.setRecordQuantise (beats[juce::jlimit (0, 4, quantise.getSelectedId())]);
    };
    quantise.setTooltip ("Alinea las notas grabadas a la grilla");
    addAndMakeVisible (quantise);

    projectB.onClick = [this] { if (onProjectMenu) onProjectMenu(); };
    settingsB.onClick = [this] { if (onSettings) onSettings(); };
    addAndMakeVisible (projectB);
    addAndMakeVisible (settingsB);

    projectName.setColour (juce::Label::textColourId, theme::dim);
    projectName.setFont (juce::FontOptions (13.0f));
    projectName.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (projectName);
}

void TransportBar::setMode (AppMode m, bool notify)
{
    mode = m;
    loopMode.setToggleState (m == AppMode::loop, juce::dontSendNotification);
    proMode.setToggleState (m == AppMode::pro, juce::dontSendNotification);

    if (notify && onModeChanged)
        onModeChanged (m);
}

void TransportBar::refresh()
{
    const bool playing = session.isPlaying();
    const bool recording = session.isRecording();

    playB.setIcon (playing && ! recording ? IconButton::Icon::pause : IconButton::Icon::play);
    playB.setToggleState (playing && ! recording, juce::dontSendNotification);

    const bool flash = recording && ((juce::Time::getMillisecondCounter() / 500) % 2 == 0);
    recB.setToggleState (recording && flash, juce::dontSendNotification);
    metronome.setToggleState (session.isMetronomeOn(), juce::dontSendNotification);
    countIn.setToggleState (session.isCountInOn(), juce::dontSendNotification);
    loopB.setToggleState (session.isLooping(), juce::dontSendNotification);

    if (! tempo.isMouseButtonDown() && std::abs (tempo.getValue() - session.getTempo()) > 0.4)
        tempo.setValue (session.getTempo(), juce::dontSendNotification);

    const double pos = session.getPositionSeconds();
    const auto text = formatPosition (session, pos) + "    " + formatTime (pos);

    if (position.getText() != text)
        position.setText (text, juce::dontSendNotification);

    const auto name = session.getProjectName();

    if (projectName.getText() != name)
        projectName.setText (name, juce::dontSendNotification);
}

void TransportBar::paint (juce::Graphics& g)
{
    g.fillAll (theme::panel);
    g.setColour (theme::line);
    g.fillRect (0, getHeight() - 1, getWidth(), 1);
}

void TransportBar::resized()
{
    auto r = getLocalBounds().reduced (12, 9);

    logo.setBounds (r.removeFromLeft (118));
    loopMode.setBounds (r.removeFromLeft (64));
    r.removeFromLeft (4);
    proMode.setBounds (r.removeFromLeft (64));
    r.removeFromLeft (24);

    for (auto* b : { &rewind, &stopB, &playB, &recB })
    {
        b->setBounds (r.removeFromLeft (44));
        r.removeFromLeft (6);
    }

    r.removeFromLeft (10);
    position.setBounds (r.removeFromLeft (190));
    r.removeFromLeft (14);
    tempoLabel.setBounds (r.removeFromLeft (34));
    tempo.setBounds (r.removeFromLeft (120));
    r.removeFromLeft (12);
    metronome.setBounds (r.removeFromLeft (40));
    r.removeFromLeft (6);
    countIn.setBounds (r.removeFromLeft (66));
    r.removeFromLeft (6);
    loopB.setBounds (r.removeFromLeft (40));

    settingsB.setBounds (r.removeFromRight (80));
    r.removeFromRight (6);
    projectB.setBounds (r.removeFromRight (92));
    r.removeFromRight (10);
    quantise.setBounds (r.removeFromRight (140));
    r.removeFromRight (8);
    projectName.setBounds (r.removeFromRight (juce::jmin (220, r.getWidth())));
}
} // namespace zapada
