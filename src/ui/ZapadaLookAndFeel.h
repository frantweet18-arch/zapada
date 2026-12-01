#pragma once

#include "engine/TrackKinds.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace zapada
{
/** Colores de toda la interfaz. */
namespace theme
{
    inline const juce::Colour background { 0xff14161b };
    inline const juce::Colour panel      { 0xff1c1f26 };
    inline const juce::Colour panelHi    { 0xff252932 };
    inline const juce::Colour line       { 0xff2d313c };
    inline const juce::Colour text       { 0xffe8eaf0 };
    inline const juce::Colour dim        { 0xff8e94a4 };
    inline const juce::Colour accent     { 0xff4c8dff };
    inline const juce::Colour record     { 0xffef4f55 };
    inline const juce::Colour good       { 0xff3fbf86 };
    inline const juce::Colour warn       { 0xffffb84d };
}

/** Compatibilidad con el nombre viejo. */
inline juce::Colour keyboardColour (int index)   { return trackColour (index); }

/** Tema oscuro, botones grandes y pocos adornos. */
class ZapadaLookAndFeel : public juce::LookAndFeel_V4
{
public:
    ZapadaLookAndFeel()
    {
        setColour (juce::ResizableWindow::backgroundColourId, theme::background);
        setColour (juce::DocumentWindow::backgroundColourId,  theme::background);
        setColour (juce::TextButton::buttonColourId,          theme::panelHi);
        setColour (juce::TextButton::buttonOnColourId,        theme::accent);
        setColour (juce::TextButton::textColourOffId,         theme::text);
        setColour (juce::TextButton::textColourOnId,          juce::Colours::white);
        setColour (juce::Label::textColourId,                 theme::text);
        setColour (juce::TextEditor::backgroundColourId,      theme::panel);
        setColour (juce::TextEditor::textColourId,            theme::text);
        setColour (juce::TextEditor::outlineColourId,         theme::line);
        setColour (juce::TextEditor::focusedOutlineColourId,  theme::accent);
        setColour (juce::PopupMenu::backgroundColourId,       theme::panel);
        setColour (juce::PopupMenu::textColourId,             theme::text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, theme::accent);
        setColour (juce::AlertWindow::backgroundColourId,     theme::panel);
        setColour (juce::AlertWindow::textColourId,           theme::text);
        setColour (juce::ListBox::backgroundColourId,         theme::panel);
        setColour (juce::ScrollBar::thumbColourId,            theme::line.brighter (0.3f));
        setColour (juce::Slider::thumbColourId,               juce::Colours::white);
        setColour (juce::Slider::trackColourId,               theme::accent);
        setColour (juce::Slider::backgroundColourId,          theme::line);
        setColour (juce::Slider::rotarySliderFillColourId,    theme::accent);
        setColour (juce::Slider::rotarySliderOutlineColourId, theme::line);
        setColour (juce::ComboBox::backgroundColourId,        theme::panelHi);
        setColour (juce::ComboBox::textColourId,              theme::text);
        setColour (juce::ComboBox::outlineColourId,           theme::line);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override
    {
        return juce::FontOptions ((float) juce::jmin (16, buttonHeight - 8));
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& bg,
                               bool highlighted, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        auto c = bg;

        if (b.getToggleState())
            c = findColour (juce::TextButton::buttonOnColourId);

        if (down)             c = c.brighter (0.15f);
        else if (highlighted) c = c.brighter (0.08f);

        if (! b.isEnabled())
            c = c.withAlpha (0.4f);

        g.setColour (c);
        g.fillRoundedRectangle (r, 6.0f);
    }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                           juce::Slider::SliderStyle style, juce::Slider& s) override
    {
        if (style == juce::Slider::LinearVertical)
        {
            const float cx = (float) x + (float) w * 0.5f;
            g.setColour (theme::line);
            g.fillRoundedRectangle (cx - 3.0f, (float) y, 6.0f, (float) h, 3.0f);
            g.setColour (s.findColour (juce::Slider::trackColourId));
            g.fillRoundedRectangle (cx - 3.0f, pos, 6.0f, (float) (y + h) - pos, 3.0f);
            g.setColour (juce::Colours::white);
            g.fillRoundedRectangle (cx - 13.0f, pos - 6.0f, 26.0f, 12.0f, 4.0f);
            g.setColour (theme::background);
            g.fillRect (cx - 9.0f, pos - 0.75f, 18.0f, 1.5f);
        }
        else
        {
            LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, 0, 0, style, s);
        }
    }
};
} // namespace zapada
