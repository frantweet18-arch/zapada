#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

namespace zapada
{
/** Tarjeta de un teclado conectado: nombre, instrumento y color. Un clic abre el selector. */
class KeyboardCard : public juce::Component
{
public:
    KeyboardCard (juce::String keyboardName, juce::String instrumentLabel, int colourIndex);

    void setInstrumentLabel (const juce::String&);
    std::function<void()> onClick;

    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override  { hover = true;  repaint(); }
    void mouseExit  (const juce::MouseEvent&) override  { hover = false; repaint(); }

private:
    juce::String name, instrument;
    int colourIndex;
    bool hover = false;
};
} // namespace zapada
