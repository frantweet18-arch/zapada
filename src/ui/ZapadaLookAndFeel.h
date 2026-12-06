#pragma once

#include "engine/TrackKinds.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <BinaryData.h>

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

    /** Inter (viene con la app) para todo menos los números del reloj: así se ve igual en Mac y en Windows. */
    juce::Typeface::Ptr getTypefaceForFont (const juce::Font& f) override
    {
        if (f.getTypefaceName() == juce::Font::getDefaultMonospacedFontName())
            return LookAndFeel_V4::getTypefaceForFont (f);

        static const juce::Typeface::Ptr regular = juce::Typeface::createSystemTypefaceFor (ZapadaFonts::InterRegular_ttf, ZapadaFonts::InterRegular_ttfSize);
        static const juce::Typeface::Ptr bold = juce::Typeface::createSystemTypefaceFor (ZapadaFonts::InterBold_ttf, ZapadaFonts::InterBold_ttfSize);

        auto& t = f.isBold() ? bold : regular;
        return t != nullptr ? t : LookAndFeel_V4::getTypefaceForFont (f);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override
    {
        return juce::FontOptions ((float) juce::jlimit (11, 15, buttonHeight - 9));
    }

    /** Texto de botones con poco margen: en los botones chicos (M, S, Auto) JUCE dejaba tanto
        borde que la letra quedaba diminuta. */
    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        g.setFont (getTextButtonFont (b, b.getHeight()));
        g.setColour (b.findColour (b.getToggleState() ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId)
                         .withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.5f));
        g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (juce::jmin (6, b.getWidth() / 10), 2),
                          juce::Justification::centred, 2, 0.85f);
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

    /** Perillas que usan todo su lugar (las de JUCE dejan 10 px de margen y en el mezclador
        quedaban como puntitos). Las que van de -1 a 1 (paneo) se pintan desde el centro. */
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float start, float end, juce::Slider& s) override
    {
        auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (2.0f);
        const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;

        if (radius < 4.0f)
            return;

        const auto centre = bounds.getCentre();
        const float lineW = juce::jmax (2.0f, radius * 0.2f);
        const float arcR = radius - lineW * 0.5f;
        const float angle = start + pos * (end - start);
        const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
        const float from = bipolar ? (start + end) * 0.5f : start;

        juce::Path track;
        track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, start, end, true);
        g.setColour (theme::line);
        g.strokePath (track, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        if (s.isEnabled() && std::abs (angle - from) > 0.001f)
        {
            juce::Path value;
            value.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
            g.setColour (s.findColour (juce::Slider::rotarySliderFillColourId));
            g.strokePath (value, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        const float bodyR = arcR - lineW * 1.1f;
        g.setColour (theme::panelHi.brighter (0.1f));
        g.fillEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);

        const auto tip = centre.getPointOnCircumference (bodyR * 0.85f, angle);
        g.setColour (juce::Colours::white);
        g.drawLine (centre.x, centre.y, tip.x, tip.y, juce::jmax (1.5f, lineW * 0.7f));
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
