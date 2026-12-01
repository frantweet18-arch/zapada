#pragma once

#include "engine/BuiltInInstruments.h"
#include "engine/Text.h"
#include <functional>

namespace zapada
{
/** Selector de instrumentos: categorías a la izquierda, instrumentos a la derecha y buscador.
    Cada clic cambia el sonido al instante (se escucha tocando el teclado). */
class InstrumentPicker : public juce::Component
{
public:
    InstrumentPicker (const BuiltInInstruments&, juce::String currentId, juce::String onlyCategory = {});

    /** Se llama cada vez que eligen un instrumento. */
    std::function<void (const juce::String& instrumentId)> onPick;
    std::function<void()> onDone;

    void resized() override;
    void paint (juce::Graphics&) override;

    /** Abre el selector en una ventanita encima de todo. */
    static void show (const juce::String& title, const BuiltInInstruments&, const juce::String& currentId,
                      std::function<void (const juce::String&)> onPick, const juce::String& onlyCategory = {});

private:
    struct Model : public juce::ListBoxModel
    {
        std::function<int()> count;
        std::function<juce::String (int)> text;
        std::function<void (int)> selected;
        int getNumRows() override                                   { return count(); }
        void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool isSelected) override;
        void selectedRowsChanged (int row) override                 { if (row >= 0) selected (row); }
    };

    void refreshInstruments();
    void pickRow (int row);

    const BuiltInInstruments& library;
    juce::String currentId;
    bool refreshing = false;
    std::vector<juce::String> categories;
    std::vector<const InstrumentInfo*> shown;

    Model categoryModel, instrumentModel;
    juce::ListBox categoryList, instrumentList;
    juce::TextEditor search;
    juce::TextButton done { "Listo" };
    juce::Label hint { {}, u8"Elegí uno y tocá el teclado: cambia al instante."_s };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (InstrumentPicker)
};
} // namespace zapada
