#pragma once

#include "ArrangeView.h"
#include "EffectsView.h"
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
    void showEffects();
    ArrangeView& getArrange()   { return arrange; }
    EffectsView& getEffects()   { return effects; }
    void resetForNewEdit();
    void releaseEdit();

private:
    void showPianoRoll (bool show);

    Session& session;
    ArrangeView arrange;
    MixerView mixer;
    EffectsView effects;
    PianoRoll pianoRoll;
    bool mixerShown = false, effectsShown = false, pianoShown = false;

    juce::TextButton tracksTab { "Pistas" }, mixerTab { "Mezclador" }, effectsTab { "Efectos" };
    juce::TextButton addInstrumentB { "+ Instrumento" }, addDrumsB { u8"+ Batería"_s },
                     addMicB { u8"+ Micrófono"_s }, addGuitarB { "+ Guitarra" };
    juce::Label hint;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ProView)
};
} // namespace zapada
