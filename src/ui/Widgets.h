#pragma once

#include "ZapadaLookAndFeel.h"
#include "engine/Session.h"

namespace zapada
{
/** Botón con ícono dibujado (no depende de tipografías). */
class IconButton : public juce::Button
{
public:
    enum class Icon { play, pause, stop, record, rewind, loop, plus, cross, metronome, pencil };

    IconButton (Icon i, juce::Colour on = theme::accent) : juce::Button ({}), icon (i), onColour (on) {}

    void setIcon (Icon i)           { icon = i; repaint(); }
    void setOnColour (juce::Colour c) { onColour = c; repaint(); }

    /** ¿El último clic fue con el botón derecho (o Ctrl+clic en Mac)? */
    bool wasRightClick() const noexcept     { return lastRightClick; }
    void clicked (const juce::ModifierKeys& m) override     { lastRightClick = m.isPopupMenu(); }

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        const bool on = getToggleState();

        auto fill = on ? onColour : theme::panelHi.brighter (highlighted ? 0.12f : 0.0f);

        if (down)
            fill = fill.brighter (0.15f);

        g.setColour (fill);

        g.fillRoundedRectangle (r, 7.0f);

        auto c = r.reduced (r.getHeight() * 0.28f);
        g.setColour (on ? juce::Colours::white : theme::text);
        juce::Path p;

        switch (icon)
        {
            case Icon::play:     p.addTriangle (c.getX(), c.getY(), c.getX(), c.getBottom(), c.getRight(), c.getCentreY()); g.fillPath (p); break;
            case Icon::pause:    g.fillRect (c.removeFromLeft (c.getWidth() * 0.38f)); c.removeFromLeft (c.getWidth() * 0.25f); g.fillRect (c); break;
            case Icon::stop:     g.fillRoundedRectangle (c, 2.0f); break;
            case Icon::record:   g.setColour (on ? juce::Colours::white : theme::record); g.fillEllipse (c); break;
            case Icon::rewind:   g.fillRect (c.removeFromLeft (c.getWidth() * 0.18f));
                                 p.addTriangle (c.getRight(), c.getY(), c.getRight(), c.getBottom(), c.getX() + 2.0f, c.getCentreY()); g.fillPath (p); break;
            case Icon::loop:     { auto e = c.reduced (1.5f); g.drawEllipse (e, 2.0f);
                                   p.addTriangle (e.getRight() - 4.0f, e.getCentreY() - 8.0f, e.getRight() + 3.0f, e.getCentreY() - 1.0f, e.getRight() - 9.0f, e.getCentreY() - 1.0f);
                                   g.fillPath (p); break; }
            case Icon::plus:     g.fillRect (c.getCentreX() - 1.2f, c.getY(), 2.4f, c.getHeight()); g.fillRect (c.getX(), c.getCentreY() - 1.2f, c.getWidth(), 2.4f); break;
            case Icon::cross:    g.drawLine (c.getX(), c.getY(), c.getRight(), c.getBottom(), 2.2f); g.drawLine (c.getRight(), c.getY(), c.getX(), c.getBottom(), 2.2f); break;
            case Icon::metronome: p.startNewSubPath (c.getX(), c.getBottom()); p.lineTo (c.getCentreX() - 3, c.getY()); p.lineTo (c.getCentreX() + 3, c.getY()); p.lineTo (c.getRight(), c.getBottom()); p.closeSubPath();
                                 g.strokePath (p, juce::PathStrokeType (2.0f)); g.drawLine (c.getCentreX(), c.getBottom() - 3, c.getCentreX() + 5, c.getY() + 3, 2.0f); break;
            case Icon::pencil:   g.drawLine (c.getX(), c.getBottom(), c.getRight(), c.getY(), 3.0f); break;
        }
    }

private:
    Icon icon;
    juce::Colour onColour;
    bool lastRightClick = false;
};

/** Medidor de nivel vertical, con caída suave. */
class LevelMeterView : public juce::Component
{
public:
    void setLevelDb (float dbL, float dbR)
    {
        const float a = dbToPos (dbL), b = dbToPos (dbR);
        levelL = std::max (a, levelL * 0.86f);
        levelR = std::max (b, levelR * 0.86f);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        const float w = (r.getWidth() - 2.0f) / 2.0f;

        for (int ch = 0; ch < 2; ++ch)
        {
            auto bar = juce::Rectangle<float> (r.getX() + (float) ch * (w + 2.0f), r.getY(), w, r.getHeight());
            g.setColour (theme::background);
            g.fillRoundedRectangle (bar, 2.0f);

            const float level = ch == 0 ? levelL : levelR;
            auto fill = bar.withTop (bar.getBottom() - bar.getHeight() * level);

            g.setGradientFill (juce::ColourGradient (theme::good, 0.0f, bar.getBottom(), theme::record, 0.0f, bar.getY(), false));
            g.saveState();
            g.reduceClipRegion (fill.toNearestInt());
            g.fillRoundedRectangle (bar, 2.0f);
            g.restoreState();
        }
    }

private:
    static float dbToPos (float db)   { return juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f); }
    float levelL = 0.0f, levelR = 0.0f;
};

/** Lee el nivel de un plugin medidor de Tracktion. */
class MeterReader
{
public:
    void attach (te::LevelMeterPlugin* plugin)
    {
        detach();
        owner = plugin;

        if (owner != nullptr)
            owner->measurer.addClient (client);
    }

    void detach()
    {
        if (owner != nullptr)
            owner->measurer.removeClient (client);

        owner = nullptr;
    }

    ~MeterReader() { detach(); }

    void read (float& dbL, float& dbR)
    {
        dbL = dbR = -100.0f;

        if (owner != nullptr)
        {
            dbL = client.getAndClearAudioLevel (0).dB;
            dbR = client.getAndClearAudioLevel (1).dB;
        }
    }

private:
    juce::ReferenceCountedObjectPtr<te::LevelMeterPlugin> owner;
    te::LevelMeasurer::Client client;
};

/** Texto del tipo «Compás 3 · tiempo 2» a partir de segundos. */
inline juce::String formatPosition (const Session& s, double seconds)
{
    const double beat = std::max (0.0, seconds) * s.getTempo() / 60.0;
    const int bar = (int) (beat / 4.0) + 1;
    const int inBar = (int) std::fmod (beat, 4.0) + 1;
    return juce::String (bar) + " . " + juce::String (inBar);
}

inline juce::String formatTime (double seconds)
{
    seconds = std::max (0.0, seconds);
    const int m = (int) (seconds / 60.0);
    const double s = seconds - m * 60.0;
    return juce::String (m) + ":" + juce::String (s, 1).paddedLeft ('0', 4);
}

/** Pinta un ícono de nota/ritmo mínimo dentro de un clip MIDI. */
inline void paintMidiPreview (juce::Graphics& g, te::MidiClip& clip, juce::Rectangle<float> area, juce::Colour colour)
{
    const auto& notes = clip.getSequence().getNotes();

    if (notes.isEmpty())
        return;

    const double len = std::max (0.25, clip.getLengthInBeats().inBeats());
    int lo = 127, hi = 0;

    for (auto* n : notes)
    {
        lo = std::min (lo, n->getNoteNumber());
        hi = std::max (hi, n->getNoteNumber());
    }

    const float span = (float) std::max (12, hi - lo + 1);
    const float noteH = std::max (2.0f, std::min (6.0f, area.getHeight() / span));
    g.setColour (colour);

    for (auto* n : notes)
    {
        const float x = area.getX() + area.getWidth() * (float) (n->getStartBeat().inBeats() / len);
        const float w = std::max (2.0f, area.getWidth() * (float) (n->getLengthBeats().inBeats() / len));
        const float y = area.getBottom() - noteH - (area.getHeight() - noteH) * (float) (n->getNoteNumber() - lo) / span;
        g.fillRoundedRectangle (x, y, std::min (w, area.getRight() - x), noteH, 1.0f);
    }
}
} // namespace zapada
