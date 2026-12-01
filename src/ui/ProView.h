#pragma once

#include "ArrangeView.h"
#include "engine/Text.h"
#include "MixerView.h"
#include "PianoRoll.h"

namespace zapada
{
/** Modo Pro: línea de tiempo con pistas, mezclador y piano roll. */
class ProView : public juce::Component
{
public:
    explicit ProView (Session&);

    void rebuild();
    void refresh();
    void resized() override;
    void paint (juce::Graphics& g) override   { g.fillAll (theme::background); }

    /** Abre un clip MIDI en el piano roll (se muestra abajo). */
    void editClip (te::MidiClip&);
    void addInstrument();
    void showTab (bool mixer);

private:
    void showPianoRoll (bool show);

    Session& session;
    ArrangeView arrange;
    MixerView mixer;
    PianoRoll pianoRoll;
    bool mixerShown = false, pianoShown = false;

    juce::TextButton tracksTab { "Pistas" }, mixerTab { "Mezclador" };
    juce::TextButton addInstrumentB { "+ Instrumento" }, addDrumsB { u8"+ Batería"_s },
                     addMicB { u8"+ Micrófono"_s }, addGuitarB { "+ Guitarra" };
    juce::Label hint;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ProView)
};
} // namespace zapada
