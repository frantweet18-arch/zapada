#include "KeyboardCard.h"
#include "ZapadaLookAndFeel.h"

namespace zapada
{
KeyboardCard::KeyboardCard (juce::String keyboardName, juce::String instrumentLabel, int colour)
    : name (std::move (keyboardName)), instrument (std::move (instrumentLabel)), colourIndex (colour)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void KeyboardCard::setInstrumentLabel (const juce::String& s)
{
    instrument = s;
    repaint();
}

void KeyboardCard::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (4.0f);
    const auto colour = keyboardColour (colourIndex);

    g.setColour (juce::Colour (hover ? 0xff2a2e37 : 0xff1f232b));
    g.fillRoundedRectangle (r, 10.0f);

    g.setColour (colour);
    g.fillRoundedRectangle (r.removeFromLeft (8.0f), 4.0f);

    auto text = r.reduced (16.0f, 10.0f);
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (18.0f, juce::Font::bold));
    g.drawText (name, text.removeFromTop (28.0f).toNearestInt(), juce::Justification::centredLeft, true);

    g.setColour (colour);
    g.setFont (juce::FontOptions (22.0f));
    g.drawText (instrument, text.removeFromTop (34.0f).toNearestInt(), juce::Justification::centredLeft, true);

    g.setColour (juce::Colours::grey);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText ("Clic para cambiar el instrumento", text.toNearestInt(), juce::Justification::bottomLeft, true);
}

void KeyboardCard::mouseUp (const juce::MouseEvent& e)
{
    if (e.mouseWasClicked() && onClick)
        onClick();
}
} // namespace zapada
