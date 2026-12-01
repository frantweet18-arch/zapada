#include "ProView.h"
#include "engine/Text.h"
#include "InstrumentPicker.h"

namespace zapada
{
ProView::ProView (Session& s)
    : session (s), arrange (s), mixer (s), pianoRoll (s)
{
    for (auto* b : { &tracksTab, &mixerTab })
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (11);
        addAndMakeVisible (b);
    }

    tracksTab.setToggleState (true, juce::dontSendNotification);
    tracksTab.onClick = [this] { showTab (false); };
    mixerTab.onClick  = [this] { showTab (true); };

    addAndMakeVisible (addInstrumentB);
    addAndMakeVisible (addDrumsB);
    addAndMakeVisible (addMicB);
    addAndMakeVisible (addGuitarB);

    addInstrumentB.onClick = [this] { addInstrument(); };
    addDrumsB.onClick = [this] { session.addInstrumentTrack ("drums"); };
    addMicB.onClick = [this] { session.addAudioTrack (0); };
    addGuitarB.onClick = [this] { session.addAudioTrack (1); };
    addInstrumentB.setTooltip (u8"Una pista de piano, bajo, cuerdas… para escribir o grabar con un teclado"_s);
    addMicB.setTooltip (u8"Entrada 1 de la interfaz de audio (micrófono, XLR)"_s);
    addGuitarB.setTooltip ("Entrada 2 de la interfaz de audio (guitarra o instrumento)");

    hint.setColour (juce::Label::textColourId, theme::dim);
    hint.setFont (juce::FontOptions (13.0f));
    hint.setJustificationType (juce::Justification::centredRight);
    hint.setText (u8"Doble clic en un clip de teclado = piano roll  ·  S = dividir  ·  Supr = borrar  ·  Cmd/Ctrl + rueda = zoom"_s,
                  juce::dontSendNotification);
    addAndMakeVisible (hint);

    addAndMakeVisible (arrange);
    addChildComponent (mixer);
    addChildComponent (pianoRoll);

    arrange.onEditMidiClip = [this] (te::MidiClip& c) { editClip (c); };
    arrange.onSelectionChanged = [this]
    {
        // si el clip seleccionado es MIDI y el piano roll está abierto, lo sigue
        if (pianoShown)
            if (auto* mc = dynamic_cast<te::MidiClip*> (arrange.getSelectedClip()))
                pianoRoll.setClip (mc);
    };
    pianoRoll.onClose = [this] { showPianoRoll (false); };
}

void ProView::addInstrument()
{
    auto* t = session.addInstrumentTrack ("piano");

    if (t == nullptr)
        return;

    const auto id = t->itemID;
    InstrumentPicker::show ("Instrumento de la pista nueva", session.getInstruments(), "piano",
                            [this, id] (const juce::String& inst)
                            {
                                if (auto* tt = session.findTrack (id))
                                    session.setTrackInstrument (*tt, inst);
                            });
}

void ProView::showTab (bool showMixer)
{
    mixerShown = showMixer;
    arrange.setVisible (! showMixer);
    mixer.setVisible (showMixer);
    pianoRoll.setVisible (pianoShown && ! showMixer);
    resized();
}

void ProView::showPianoRoll (bool show)
{
    pianoShown = show;
    pianoRoll.setVisible (show && ! mixerShown);
    resized();
}

void ProView::editClip (te::MidiClip& c)
{
    pianoRoll.setClip (&c);
    showPianoRoll (true);
}

void ProView::rebuild()
{
    arrange.rebuild();
    mixer.rebuild();
    pianoRoll.setClip (nullptr);
    showPianoRoll (false);
}

void ProView::refresh()
{
    if (mixerShown)
        mixer.refresh();
    else
        arrange.refresh();

    if (pianoShown)
        pianoRoll.refresh();
}

void ProView::resized()
{
    auto r = getLocalBounds();
    auto bar = r.removeFromTop (44).reduced (10, 6);

    tracksTab.setBounds (bar.removeFromLeft (84));
    bar.removeFromLeft (4);
    mixerTab.setBounds (bar.removeFromLeft (104));
    bar.removeFromLeft (20);

    for (auto* b : { &addInstrumentB, &addDrumsB, &addMicB, &addGuitarB })
    {
        b->setBounds (bar.removeFromLeft (b == &addInstrumentB ? 124 : 104));
        bar.removeFromLeft (6);
    }

    hint.setBounds (bar);

    if (pianoShown && ! mixerShown)
        pianoRoll.setBounds (r.removeFromBottom (juce::jmin (330, r.getHeight() / 2)));

    arrange.setBounds (r);
    mixer.setBounds (r);
}
} // namespace zapada
