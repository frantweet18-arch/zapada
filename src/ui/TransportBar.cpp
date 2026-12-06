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
    recB.onClick   = [this]
    {
        if (recB.wasRightClick())
            showRecordMenu();
        else
            session.toggleRecord();
    };
    playB.setTooltip ("Reproducir / pausar (barra espaciadora)");
    recB.setTooltip (u8"Grabar lo que tocás en las pistas armadas (clic derecho: opciones de grabación)"_s);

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
    const auto text = compactPosition ? formatPosition (session, pos)
                                      : formatPosition (session, pos) + "    " + formatTime (pos);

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

void TransportBar::showRecordMenu()
{
    juce::PopupMenu m;
    m.addSectionHeader ("Al grabar");

    for (int i = 1; i <= quantise.getNumItems(); ++i)
        m.addItem (i, quantise.getItemText (i - 1), true, quantise.getSelectedId() == i);

    m.addSeparator();
    m.addItem (100, u8"Un compás de cuenta antes de grabar"_s, true, session.isCountInOn());

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&recB), [this] (int r)
    {
        if (r >= 1 && r <= quantise.getNumItems())
            quantise.setSelectedId (r);          // dispara onChange
        else if (r == 100)
            session.setCountIn (! session.isCountInOn());
    });
}

void TransportBar::resized()
{
    // La barra se arma por escalones según el ancho: primero se esconde el nombre del proyecto,
    // después se achica todo y, en ventanas muy angostas, la cuantización pasa al menú del botón
    // de grabar (clic derecho). Nunca se pisan los controles.
    // con todo a tamaño normal la barra necesita ~1380 px; por debajo se usa la versión compacta
    const int w = getWidth();
    const bool medium = w >= 1380;
    compactPosition = ! medium;

    auto r = getLocalBounds().reduced (medium ? 12 : 8, 9);

    logo.setFont (juce::FontOptions (medium ? 26.0f : 21.0f, juce::Font::bold));
    logo.setBounds (r.removeFromLeft (medium ? 112 : 84));
    loopMode.setBounds (r.removeFromLeft (medium ? 64 : 56));
    r.removeFromLeft (4);
    proMode.setBounds (r.removeFromLeft (medium ? 64 : 56));
    r.removeFromLeft (medium ? 20 : 10);

    for (auto* b : { &rewind, &stopB, &playB, &recB })
    {
        b->setBounds (r.removeFromLeft (medium ? 44 : 38));
        r.removeFromLeft (medium ? 6 : 4);
    }

    r.removeFromLeft (medium ? 8 : 4);
    position.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), medium ? 22.0f : 19.0f, juce::Font::bold));
    position.setBounds (r.removeFromLeft (medium ? 184 : 104));
    r.removeFromLeft (medium ? 12 : 6);

    tempoLabel.setVisible (medium);

    if (medium)
        tempoLabel.setBounds (r.removeFromLeft (36));

    tempo.setTextBoxStyle (juce::Slider::TextBoxLeft, false, medium ? 56 : 46, 30);
    tempo.setBounds (r.removeFromLeft (medium ? 120 : 100));
    r.removeFromLeft (medium ? 12 : 6);
    metronome.setBounds (r.removeFromLeft (medium ? 40 : 36));
    r.removeFromLeft (medium ? 6 : 4);
    countIn.setBounds (r.removeFromLeft (medium ? 70 : 62));
    r.removeFromLeft (medium ? 6 : 4);
    loopB.setBounds (r.removeFromLeft (medium ? 40 : 36));
    r.removeFromLeft (8);

    // derecha
    settingsB.setBounds (r.removeFromRight (medium ? 84 : 74));
    r.removeFromRight (medium ? 6 : 4);
    projectB.setBounds (r.removeFromRight (medium ? 94 : 84));
    r.removeFromRight (medium ? 10 : 6);

    // lo que no entra completo no se muestra (la cuantización sigue en el clic derecho de ●)
    const int qW = medium ? 140 : 118;
    quantise.setVisible (r.getWidth() >= qW);

    if (quantise.isVisible())
    {
        quantise.setBounds (r.removeFromRight (qW).withSizeKeepingCentre (qW, juce::jmin (36, r.getHeight())));
        r.removeFromRight (8);
    }

    projectName.setVisible (r.getWidth() >= 90);

    if (projectName.isVisible())
        projectName.setBounds (r.removeFromRight (juce::jmin (240, r.getWidth())));
}
} // namespace zapada
