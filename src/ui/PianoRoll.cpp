#include "PianoRoll.h"
#include "engine/Text.h"
#include "plugins/LiveSynthPlugin.h"
#include <cmath>

namespace zapada
{
PianoRoll::PianoRoll (Session& s)
    : session (s)
{
    title.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    addAndMakeVisible (title);

    grid.addItem ("Grilla: negras", 1);
    grid.addItem ("Grilla: corcheas", 2);
    grid.addItem ("Grilla: semicorcheas", 3);
    grid.setSelectedId (3, juce::dontSendNotification);
    grid.onChange = [this] { repaint(); };
    addAndMakeVisible (grid);

    quantiseB.onClick = [this]
    {
        if (clip == nullptr)
            return;

        const double q = gridBeats();
        auto* um = &session.getEdit().getUndoManager();
        juce::Array<te::MidiNote*> notes = clip->getSequence().getNotes();

        for (auto* n : notes)
            n->setStartAndLength (tracktion::BeatPosition::fromBeats (std::max (0.0, std::round (n->getStartBeat().inBeats() / q) * q)),
                                  tracktion::BeatDuration::fromBeats (std::max (q * 0.5, n->getLengthBeats().inBeats())), um);

        session.markDirty();
        repaint();
    };
    addAndMakeVisible (quantiseB);

    closeB.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (closeB);

    setWantsKeyboardFocus (true);
    startTimer (250);
}

PianoRoll::~PianoRoll()
{
    stopTimer();
}

void PianoRoll::setClip (te::MidiClip* c)
{
    clip = c;
    selected = nullptr;

    needsFit = true;

    if (clip != nullptr)
    {
        title.setText (u8"Piano roll · "_s + clip->getName(), juce::dontSendNotification);
        fitToClip();
    }

    repaint();
}

void PianoRoll::fitToClip()
{
    if (clip == nullptr || getWidth() < 300)
        return;

    needsFit = false;

    const double len = std::max (4.0, clip->getLengthInBeats().inBeats());
    ppb = juce::jlimit (16.0, 220.0, (double) (std::max (200, getWidth()) - keysWidth - 24) / len);

    // la vista arranca centrada en las notas
    int lo = 127, hi = 0;

    for (auto* n : clip->getSequence().getNotes())
    {
        lo = std::min (lo, n->getNoteNumber());
        hi = std::max (hi, n->getNoteNumber());
    }

    const int centre = hi >= lo ? (lo + hi) / 2 : 60;
    scrollY = std::max (0.0, noteToY (centre) + scrollY - (double) gridArea().getHeight() * 0.5);
}

double PianoRoll::gridBeats() const
{
    switch (grid.getSelectedId())
    {
        case 1:  return 1.0;
        case 2:  return 0.5;
        default: return 0.25;
    }
}

juce::Rectangle<int> PianoRoll::gridArea() const
{
    return { keysWidth, toolbarHeight, getWidth() - keysWidth, getHeight() - toolbarHeight - velocityHeight };
}

juce::Rectangle<int> PianoRoll::velocityArea() const
{
    return { keysWidth, getHeight() - velocityHeight, getWidth() - keysWidth, velocityHeight };
}

double PianoRoll::xToBeat (double x) const    { return (x - keysWidth) / ppb; }
double PianoRoll::beatToX (double beat) const { return keysWidth + beat * ppb; }
int PianoRoll::yToNote (double y) const       { return 127 - (int) std::floor ((y - toolbarHeight + scrollY) / rowH); }
double PianoRoll::noteToY (int note) const    { return toolbarHeight + (127 - note) * rowH - scrollY; }

te::MidiNote* PianoRoll::noteAt (juce::Point<int> p, bool& edge) const
{
    edge = false;

    if (clip == nullptr)
        return nullptr;

    const auto& notes = clip->getSequence().getNotes();

    for (int i = notes.size(); --i >= 0;)
    {
        auto* n = notes[i];
        const double x1 = beatToX (n->getStartBeat().inBeats());
        const double x2 = beatToX (n->getStartBeat().inBeats() + n->getLengthBeats().inBeats());
        const double y = noteToY (n->getNoteNumber());

        if (p.x >= x1 && p.x <= x2 && p.y >= y && p.y <= y + rowH)
        {
            edge = p.x > x2 - 6.0;
            return n;
        }
    }

    return nullptr;
}

void PianoRoll::preview (int note, int velocity)
{
    if (clip == nullptr)
        return;

    auto* track = dynamic_cast<te::AudioTrack*> (clip->getTrack());
    auto* sf2 = track != nullptr ? BuiltInInstruments::findSynth (*track) : nullptr;

    if (sf2 == nullptr)
        return;

    if (lastPreviewNote >= 0)
        sf2->pushLiveMidi (juce::MidiMessage::noteOff (1, lastPreviewNote));

    sf2->pushLiveMidi (juce::MidiMessage::noteOn (1, note, (juce::uint8) velocity));
    lastPreviewNote = note;
    pendingOff = 2;      // en medio segundo se suelta
}

void PianoRoll::timerCallback()
{
    if (pendingOff > 0 && --pendingOff == 0 && lastPreviewNote >= 0 && clip != nullptr)
        if (auto* track = dynamic_cast<te::AudioTrack*> (clip->getTrack()))
            if (auto* sf2 = BuiltInInstruments::findSynth (*track))
            {
                sf2->pushLiveMidi (juce::MidiMessage::noteOff (1, lastPreviewNote));
                lastPreviewNote = -1;
            }
}

void PianoRoll::refresh()
{
    if (clip != nullptr && clip->getTrack() == nullptr)
    {
        clip = nullptr;

        if (onClose)
            onClose();

        return;
    }

    repaint();
}

//==============================================================================
void PianoRoll::paint (juce::Graphics& g)
{
    g.fillAll (theme::background);

    if (clip == nullptr)
        return;

    auto* track = dynamic_cast<te::AudioTrack*> (clip->getTrack());
    const auto colour = track != nullptr && ! track->getColour().isTransparent() ? track->getColour().withAlpha (1.0f) : theme::accent;
    auto area = gridArea();

    g.saveState();
    g.reduceClipRegion (area);

    // filas: las teclas negras más oscuras
    for (int n = 127; n >= 0; --n)
    {
        const double y = noteToY (n);

        if (y > area.getBottom() || y + rowH < area.getY())
            continue;

        const int pc = n % 12;
        const bool black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
        g.setColour (black ? theme::background.darker (0.3f) : theme::panel.withAlpha (0.55f));
        g.fillRect ((float) area.getX(), (float) y, (float) area.getWidth(), (float) rowH);
        g.setColour (pc == 0 ? theme::line.brighter (0.2f) : theme::line.withAlpha (0.4f));
        g.fillRect ((float) area.getX(), (float) (y + rowH - 1.0), (float) area.getWidth(), 1.0f);
    }

    // líneas de pulsos y compases
    const double lenBeats = clip->getLengthInBeats().inBeats();
    const double q = gridBeats();

    for (double b = 0.0; b <= lenBeats + 1.0e-6; b += q)
    {
        const bool bar = std::fmod (b, 4.0) < 1.0e-6, beat = std::fmod (b, 1.0) < 1.0e-6;
        g.setColour (bar ? theme::line.brighter (0.5f) : beat ? theme::line.brighter (0.15f) : theme::line.withAlpha (0.45f));
        g.fillRect ((float) beatToX (b), (float) area.getY(), 1.0f, (float) area.getHeight());
    }

    // fuera del clip, oscurecido
    const float endX = (float) beatToX (lenBeats);

    if (endX < area.getRight())
    {
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.fillRect (endX, (float) area.getY(), (float) area.getRight() - endX, (float) area.getHeight());
    }

    for (auto* n : clip->getSequence().getNotes())
    {
        const double x1 = beatToX (n->getStartBeat().inBeats());
        const double x2 = beatToX (n->getStartBeat().inBeats() + n->getLengthBeats().inBeats());
        const double y = noteToY (n->getNoteNumber());
        juce::Rectangle<float> r ((float) x1, (float) y + 1.0f, std::max (3.0f, (float) (x2 - x1) - 1.0f), (float) rowH - 2.0f);

        g.setColour (colour.withMultipliedBrightness (0.6f + 0.6f * (float) n->getVelocity() / 127.0f));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (n == selected ? juce::Colours::white : colour.brighter (0.3f));
        g.drawRoundedRectangle (r, 3.0f, n == selected ? 2.0f : 1.0f);
    }

    // cursor de reproducción
    const double posBeat = (session.getPositionSeconds() - clip->getPosition().getStart().inSeconds()) * session.getTempo() / 60.0;

    if (posBeat >= 0.0 && posBeat <= lenBeats)
    {
        g.setColour (juce::Colours::white);
        g.fillRect ((float) beatToX (posBeat), (float) area.getY(), 1.5f, (float) area.getHeight());
    }

    g.restoreState();

    // teclado de la izquierda
    g.saveState();
    g.reduceClipRegion (keysWidth - 1, toolbarHeight, 1, 1);
    g.restoreState();

    for (int n = 127; n >= 0; --n)
    {
        const double y = noteToY (n);

        if (y > area.getBottom() || y + rowH < area.getY())
            continue;

        const int pc = n % 12;
        const bool black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
        juce::Rectangle<float> key (0.0f, (float) y, black ? keysWidth * 0.62f : (float) keysWidth - 1.0f, (float) rowH);
        g.setColour (black ? juce::Colour (0xff22252d) : juce::Colour (0xffdfe2ea));
        g.fillRect (key.getIntersection (juce::Rectangle<float> (0.0f, (float) area.getY(), (float) keysWidth, (float) area.getHeight())));

        if (pc == 0)
        {
            g.setColour (juce::Colour (0xff22252d));
            g.setFont (juce::FontOptions (10.5f));
            g.drawText ("C" + juce::String (n / 12 - 1), (int) keysWidth - 28, (int) y, 26, (int) rowH, juce::Justification::centredRight);
        }
    }

    // zona de fuerza
    auto va = velocityArea();
    g.setColour (theme::panel);
    g.fillRect (va);
    g.setColour (theme::dim);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("Fuerza", 4, va.getY(), keysWidth - 6, va.getHeight(), juce::Justification::centred);

    for (auto* n : clip->getSequence().getNotes())
    {
        const float x = (float) beatToX (n->getStartBeat().inBeats());
        const float h = (float) (va.getHeight() - 8) * (float) n->getVelocity() / 127.0f;
        g.setColour (n == selected ? juce::Colours::white : colour);
        g.fillRect (x, (float) va.getBottom() - 4.0f - h, 4.0f, h);
    }
}

void PianoRoll::resized()
{
    if (needsFit)
        fitToClip();

    auto r = getLocalBounds().removeFromTop (toolbarHeight).reduced (8, 4);
    closeB.setBounds (r.removeFromRight (74));
    r.removeFromRight (6);
    quantiseB.setBounds (r.removeFromRight (92));
    r.removeFromRight (6);
    grid.setBounds (r.removeFromRight (170));
    title.setBounds (r);
}

//==============================================================================
void PianoRoll::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    drag = Drag::none;

    if (clip == nullptr)
        return;

    if (velocityArea().contains (e.getPosition()))
    {
        // la barra de fuerza más cercana
        te::MidiNote* best = nullptr;
        double bestD = 12.0;

        for (auto* n : clip->getSequence().getNotes())
        {
            const double d = std::abs (beatToX (n->getStartBeat().inBeats()) + 2.0 - e.x);

            if (d < bestD)
            {
                bestD = d;
                best = n;
            }
        }

        selected = best;
        drag = best != nullptr ? Drag::velocity : Drag::none;
        mouseDrag (e);
        return;
    }

    if (! gridArea().contains (e.getPosition()))
        return;

    bool edge = false;
    auto* n = noteAt (e.getPosition(), edge);

    if (n != nullptr && (e.mods.isPopupMenu() || e.mods.isAltDown()))
    {
        clip->getSequence().removeNote (*n, &session.getEdit().getUndoManager());
        selected = nullptr;
        session.markDirty();
        repaint();
        return;
    }

    if (n == nullptr)
    {
        const double beat = std::floor (xToBeat (e.x) / gridBeats() + 1.0e-9) * gridBeats();

        if (beat < 0.0 || beat >= clip->getLengthInBeats().inBeats())
            return;

        const int note = juce::jlimit (0, 127, yToNote (e.y));
        n = clip->getSequence().addNote (note, tracktion::BeatPosition::fromBeats (beat),
                                         tracktion::BeatDuration::fromBeats (gridBeats()), 100, 0,
                                         &session.getEdit().getUndoManager());
        edge = false;
        preview (note, 100);
    }
    else
    {
        preview (n->getNoteNumber(), n->getVelocity());
    }

    selected = n;

    if (n != nullptr)
    {
        drag = edge ? Drag::resize : Drag::move;
        dragBeatOffset = xToBeat (e.x) - n->getStartBeat().inBeats();
    }

    session.markDirty();
    repaint();
}

void PianoRoll::mouseDrag (const juce::MouseEvent& e)
{
    if (clip == nullptr || selected == nullptr || drag == Drag::none)
        return;

    auto* um = &session.getEdit().getUndoManager();
    const double q = gridBeats();

    if (drag == Drag::move)
    {
        const double start = std::max (0.0, std::round ((xToBeat (e.x) - dragBeatOffset) / q) * q);
        const int note = juce::jlimit (0, 127, yToNote (e.y));

        if (note != selected->getNoteNumber())
        {
            selected->setNoteNumber (note, um);
            preview (note, selected->getVelocity());
        }

        selected->setStartAndLength (tracktion::BeatPosition::fromBeats (start), selected->getLengthBeats(), um);
    }
    else if (drag == Drag::resize)
    {
        const double end = std::max (selected->getStartBeat().inBeats() + q, std::round (xToBeat (e.x) / q) * q);
        selected->setStartAndLength (selected->getStartBeat(), tracktion::BeatDuration::fromBeats (end - selected->getStartBeat().inBeats()), um);
    }
    else if (drag == Drag::velocity)
    {
        const auto va = velocityArea();
        const float v = juce::jlimit (0.02f, 1.0f, 1.0f - (float) (e.y - va.getY() - 4) / (float) (va.getHeight() - 8));
        selected->setVelocity (juce::jlimit (1, 127, juce::roundToInt (v * 127.0f)), um);
    }

    session.markDirty();
    repaint();
}

void PianoRoll::mouseUp (const juce::MouseEvent&)
{
    drag = Drag::none;
}

void PianoRoll::mouseDoubleClick (const juce::MouseEvent& e)
{
    bool edge = false;

    if (clip != nullptr)
        if (auto* n = noteAt (e.getPosition(), edge))
        {
            clip->getSequence().removeNote (*n, &session.getEdit().getUndoManager());
            selected = nullptr;
            session.markDirty();
            repaint();
        }
}

void PianoRoll::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (e.mods.isCommandDown() || e.mods.isCtrlDown())
        ppb = juce::jlimit (12.0, 300.0, ppb * std::pow (1.25, (double) w.deltaY * 3.0));
    else
        scrollY = juce::jlimit (0.0, 128.0 * rowH - (double) gridArea().getHeight(), scrollY - (double) w.deltaY * 220.0);

    repaint();
}

bool PianoRoll::keyPressed (const juce::KeyPress& k)
{
    if ((k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey) && clip != nullptr && selected != nullptr)
    {
        clip->getSequence().removeNote (*selected, &session.getEdit().getUndoManager());
        selected = nullptr;
        session.markDirty();
        repaint();
        return true;
    }

    return false;
}
} // namespace zapada
