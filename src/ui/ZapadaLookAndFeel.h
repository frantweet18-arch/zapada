#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace zapada
{
/** Paleta de colores de los teclados: cada uno tiene la suya. */
inline juce::Colour keyboardColour (int index)
{
    static const juce::uint32 palette[] = { 0xff4fc3f7, 0xffffb74d, 0xff81c784, 0xffba68c8,
                                            0xffe57373, 0xffffd54f, 0xff4db6ac, 0xfff06292 };
    return juce::Colour (palette[(size_t) juce::jmax (0, index) % 8]);
}

/** Tema oscuro, botones grandes y pocos adornos. */
class ZapadaLookAndFeel : public juce::LookAndFeel_V4
{
public:
    ZapadaLookAndFeel()
    {
        setColour (juce::ResizableWindow::backgroundColourId, juce::Colour (0xff15171c));
        setColour (juce::TextButton::buttonColourId,          juce::Colour (0xff2a2e37));
        setColour (juce::TextButton::buttonOnColourId,        juce::Colour (0xff3b82f6));
        setColour (juce::TextButton::textColourOffId,         juce::Colours::white);
        setColour (juce::TextButton::textColourOnId,          juce::Colours::white);
        setColour (juce::Label::textColourId,                 juce::Colour (0xffe6e8ee));
        setColour (juce::TextEditor::backgroundColourId,      juce::Colour (0xff1d2027));
        setColour (juce::TextEditor::textColourId,            juce::Colour (0xffc9ccd6));
        setColour (juce::TextEditor::outlineColourId,         juce::Colour (0xff2a2e37));
        setColour (juce::PopupMenu::backgroundColourId,       juce::Colour (0xff1d2027));
        setColour (juce::AlertWindow::backgroundColourId,     juce::Colour (0xff1d2027));
        setColour (juce::AlertWindow::textColourId,           juce::Colours::white);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override
    {
        return juce::FontOptions ((float) juce::jmin (18, buttonHeight - 8));
    }
};
} // namespace zapada
