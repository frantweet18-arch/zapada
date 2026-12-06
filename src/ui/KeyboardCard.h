#pragma once

#include "engine/Session.h"
#include "engine/Text.h"
#include "ZapadaLookAndFeel.h"
#include <functional>

namespace zapada
{
/** Tarjeta de un teclado conectado: su nombre, el instrumento que toca, los pads y una luz
    que se prende al tocar. Un clic en el instrumento abre el selector. */
class KeyboardCard : public juce::Component
{
public:
    KeyboardCard (Session&, juce::String recordId);

    const juce::String& getRecordId() const noexcept    { return recordId; }

    /** Se llama 30 veces por segundo: actualiza textos y la luz. */
    void refresh();

    std::function<void()> onInstrument;     // clic en el instrumento
    std::function<void()> onDrums;          // clic en la batería de los pads
    std::function<void (juce::Point<int>)> onMenu;     // clic derecho o en "···"

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override   { hover = 0; repaint(); }

private:
    juce::Rectangle<int> instrumentArea() const;
    juce::Rectangle<int> drumsArea() const;
    juce::Rectangle<int> menuArea() const;

    Session& session;
    juce::String recordId;
    juce::String name, instrument, drums, target;
    int colourIndex = 0;
    float activity = 0.0f;
    int hover = 0;      // 1 instrumento, 2 pads, 3 menú
};

/** Fila de tarjetas con todos los teclados conectados. */
class KeyboardStrip : public juce::Component,
                      private juce::Timer
{
public:
    explicit KeyboardStrip (Session&);
    ~KeyboardStrip() override;

    /** Se enchufó o desenchufó algo, o cambió una asignación. */
    void rebuild();
    void resized() override;
    void paint (juce::Graphics&) override;

    /** Abre el selector de instrumentos para un teclado. */
    void pickInstrument (const juce::String& recordId, bool isNewKeyboard);

private:
    void timerCallback() override;
    void pickDrums (const juce::String& recordId);
    void showMenu (const juce::String& recordId);
    void editFavourites (const juce::String& recordId);

    Session& session;
    juce::Component content;           // las tarjetas, dentro de un panel que se desliza si no entran
    juce::Viewport viewport;
    juce::OwnedArray<KeyboardCard> cards;
    juce::Label hint { {}, u8"Enchufá un teclado MIDI y listo: se asigna solo."_s };
};
} // namespace zapada
