#include "LoopView.h"
#include "engine/Text.h"
#include "InstrumentPicker.h"
#include "plugins/LiveSynthPlugin.h"
#include <cmath>

namespace zapada
{
namespace
{
constexpr int controlsHeight = 46;

struct DrumRow { int note; const char* name; float length; };

const DrumRow drumRows[] =
{
    { 49, "Platillo", 0.5f }, { 56, "Cencerro", 0.25f }, { 45, "Tom", 0.25f }, { 46, "Hi-hat abierto", 0.25f },
    { 42, "Hi-hat", 0.25f }, { 39, "Palmas", 0.25f }, { 38, "Caja", 0.25f }, { 36, "Bombo", 0.25f }
};

bool isDrumTrack (Session& s, te::AudioTrack& t)
{
    if (kindOf (t) == TrackKind::drums)
        return true;

    const auto id = s.getTrackInstrumentId (t);
    return id == "drums" || id.startsWith ("kit:");
}

juce::Colour colourFor (te::AudioTrack& t)
{
    auto c = t.getColour();
    return c.getAlpha() == 0 ? theme::accent : c.withAlpha (1.0f);
}
} // namespace

//==============================================================================
// StepSequencer
//==============================================================================
StepSequencer::StepSequencer (Session& s, LoopController& l, te::EditItemID id, int sc)
    : session (s), loop (l), trackId (id), scene (sc)
{
    if (auto* c = clip())
        bars = c->getLengthInBeats().inBeats() > 4.5 ? 2 : 1;

    title.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    title.setText (u8"Ritmo con pasos · Escena "_s + juce::String (scene + 1), juce::dontSendNotification);
    addAndMakeVisible (title);

    barsB.setButtonText (bars == 1 ? u8"1 compás"_s : "2 compases");
    barsB.onClick = [this]
    {
        bars = bars == 1 ? 2 : 1;
        barsB.setButtonText (bars == 1 ? u8"1 compás"_s : "2 compases");

        if (auto* t = session.findTrack (trackId))
            if (auto* c = loop.ensureMidiClip (*t, scene, bars))
            {
                // se agranda o se achica el clip; las notas que quedan afuera se descartan
                c->setEnd (c->getPosition().getStart() + tracktion::TimeDuration::fromSeconds (session.getBarSeconds() * bars), true);
                c->setLoopRangeBeats (c->getEditBeatRange());

                if (bars == 2)
                {
                    juce::Array<te::MidiNote*> notes = c->getSequence().getNotes();

                    for (auto* n : notes)
                        if (n->getStartBeat().inBeats() < 4.0)
                            c->getSequence().addNote (n->getNoteNumber(), tracktion::BeatPosition::fromBeats (n->getStartBeat().inBeats() + 4.0),
                                                      n->getLengthBeats(), n->getVelocity(), 0, &session.getEdit().getUndoManager());
                }
                else
                {
                    juce::Array<te::MidiNote*> notes = c->getSequence().getNotes();

                    for (auto* n : notes)
                        if (n->getStartBeat().inBeats() >= 4.0)
                            c->getSequence().removeNote (*n, &session.getEdit().getUndoManager());
                }
            }

        session.markDirty();
        resized();
        repaint();
    };
    addAndMakeVisible (barsB);

    clearB.onClick = [this]
    {
        if (auto* c = clip())
        {
            juce::Array<te::MidiNote*> notes = c->getSequence().getNotes();

            for (auto* n : notes)
                c->getSequence().removeNote (*n, &session.getEdit().getUndoManager());

            session.markDirty();
            repaint();
        }
    };
    addAndMakeVisible (clearB);

    setSize (760, 380);
    startTimerHz (20);
}

te::MidiClip* StepSequencer::clip() const
{
    if (auto* t = session.findTrack (trackId))
        return dynamic_cast<te::MidiClip*> (loop.getCell (*t, scene).clip);

    return nullptr;
}

int StepSequencer::stepsTotal() const    { return 16 * bars; }

juce::Rectangle<int> StepSequencer::gridArea() const
{
    return getLocalBounds().withTrimmedTop (50).withTrimmedLeft (130).reduced (12, 12);
}

void StepSequencer::resized()
{
    auto r = getLocalBounds().reduced (14, 10).removeFromTop (30);
    clearB.setBounds (r.removeFromRight (80));
    r.removeFromRight (6);
    barsB.setBounds (r.removeFromRight (110));
    title.setBounds (r);
}

bool StepSequencer::hasNote (te::MidiClip& c, int pitch, int step) const
{
    const double beat = step * 0.25;

    for (auto* n : c.getSequence().getNotes())
        if (n->getNoteNumber() == pitch && std::abs (n->getStartBeat().inBeats() - beat) < 0.01)
            return true;

    return false;
}

void StepSequencer::toggle (int row, int step)
{
    auto* t = session.findTrack (trackId);

    if (t == nullptr)
        return;

    auto* c = loop.ensureMidiClip (*t, scene, bars);

    if (c == nullptr)
        return;

    const int pitch = drumRows[row].note;
    const double beat = step * 0.25;
    auto* um = &session.getEdit().getUndoManager();
    bool removed = false;

    juce::Array<te::MidiNote*> notes = c->getSequence().getNotes();

    for (auto* n : notes)
        if (n->getNoteNumber() == pitch && std::abs (n->getStartBeat().inBeats() - beat) < 0.01)
        {
            c->getSequence().removeNote (*n, um);
            removed = true;
        }

    if (! removed)
    {
        c->getSequence().addNote (pitch, tracktion::BeatPosition::fromBeats (beat),
                                  tracktion::BeatDuration::fromBeats ((double) drumRows[row].length),
                                  step % 4 == 0 ? 110 : 95, 0, um);

        // se escucha al marcarlo
        if (auto* sf2 = BuiltInInstruments::findSynth (*t))
        {
            sf2->pushLiveMidi (juce::MidiMessage::noteOn (10, pitch, (juce::uint8) 100));
            juce::Timer::callAfterDelay (150, [id = t->itemID, this, pitch]
            {
                if (auto* tt = session.findTrack (id))
                    if (auto* sf = BuiltInInstruments::findSynth (*tt))
                        sf->pushLiveMidi (juce::MidiMessage::noteOff (10, pitch));
            });
        }
    }

    session.markDirty();
    repaint();
}

void StepSequencer::mouseDown (const juce::MouseEvent& e)
{
    auto area = gridArea();

    if (! area.contains (e.getPosition()))
        return;

    const float cw = (float) area.getWidth() / (float) stepsTotal();
    const float rh = (float) area.getHeight() / 8.0f;
    const int step = juce::jlimit (0, stepsTotal() - 1, (int) ((float) (e.x - area.getX()) / cw));
    const int row = juce::jlimit (0, 7, (int) ((float) (e.y - area.getY()) / rh));
    toggle (row, step);
}

void StepSequencer::paint (juce::Graphics& g)
{
    g.fillAll (theme::background);
    auto area = gridArea();
    auto* t = session.findTrack (trackId);
    const auto colour = t != nullptr ? colourFor (*t) : theme::accent;
    auto* c = clip();

    const float cw = (float) area.getWidth() / (float) stepsTotal();
    const float rh = (float) area.getHeight() / 8.0f;

    for (int row = 0; row < 8; ++row)
    {
        g.setColour (theme::dim);
        g.setFont (juce::FontOptions (14.0f));
        g.drawText (drumRows[row].name, 12, area.getY() + (int) (row * rh), 112, (int) rh, juce::Justification::centredRight);

        for (int step = 0; step < stepsTotal(); ++step)
        {
            juce::Rectangle<float> cell ((float) area.getX() + step * cw + 1.5f, (float) area.getY() + row * rh + 1.5f, cw - 3.0f, rh - 3.0f);
            const bool on = c != nullptr && hasNote (*c, drumRows[row].note, step);
            const bool strong = step % 4 == 0;

            g.setColour (on ? colour : (strong ? theme::panelHi : theme::panel));
            g.fillRoundedRectangle (cell, 4.0f);

            if (on)
            {
                g.setColour (juce::Colours::white.withAlpha (0.5f));
                g.drawRoundedRectangle (cell, 4.0f, 1.0f);
            }
        }
    }

    // barra que muestra por dónde va (cuando la celda está sonando)
    if (t != nullptr && c != nullptr)
    {
        const auto cell = loop.getCell (*t, scene);

        if (cell.playing)
        {
            const double len = session.getBarSeconds() * bars;
            const double phase = std::fmod (session.getPositionSeconds(), len) / len;
            g.setColour (juce::Colours::white.withAlpha (0.7f));
            g.fillRect ((float) area.getX() + (float) (phase * area.getWidth()), (float) area.getY(), 2.0f, (float) area.getHeight());
        }
    }
}

void StepSequencer::show (Session& s, LoopController& l, te::AudioTrack& t, int scene)
{
    l.ensureMidiClip (t, scene, 1);

    juce::DialogWindow::LaunchOptions o;
    o.dialogTitle = u8"Ritmo · "_s + t.getName();
    o.dialogBackgroundColour = theme::background;
    o.content.setOwned (new StepSequencer (s, l, t.itemID, scene));
    o.escapeKeyTriggersCloseButton = true;
    o.useNativeTitleBar = true;
    o.resizable = false;
    o.launchAsync();
}

//==============================================================================
// LoopView
//==============================================================================
LoopView::LoopView (Session& s, LoopController& l)
    : session (s), loop (l)
{
    addAndMakeVisible (barsLabel);
    barsLabel.setColour (juce::Label::textColourId, theme::dim);

    int id = 1;

    for (auto* b : { &bars1, &bars2, &bars4, &bars8 })
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (21);
        b->onClick = [this, b] { loop.setBars (b->getButtonText().getIntValue()); };
        addAndMakeVisible (b);
        ++id;
    }

    bars2.setToggleState (true, juce::dontSendNotification);
    loop.setBars (2);

    stopAll.onClick = [this] { loop.stopAll(); session.stop(); };
    toSong.onClick = [this] { songMenu(); };
    toSong.setTooltip (u8"Copia las escenas a la línea de tiempo, una atrás de otra, y abre el modo Pro"_s);
    addAndMakeVisible (stopAll);
    addAndMakeVisible (toSong);

    addInstrument.onClick = [this]
    {
        if (auto* t = session.addInstrumentTrack ("piano"))
        {
            const auto id2 = t->itemID;
            InstrumentPicker::show ("Instrumento de la pista nueva", session.getInstruments(), "piano",
                                    [this, id2] (const juce::String& inst)
                                    {
                                        if (auto* tt = session.findTrack (id2))
                                            session.setTrackInstrument (*tt, inst);
                                    });
        }
    };
    addDrums.onClick = [this] { session.addInstrumentTrack ("drums"); };
    addAndMakeVisible (addInstrument);
    addAndMakeVisible (addDrums);

    vbar.setAutoHide (false);
    vbar.addListener (this);
    addChildComponent (vbar);

    startTimerHz (20);
}

LoopView::~LoopView()
{
    stopTimer();
}

int LoopView::colWidth() const
{
    const int bar = vbar.isVisible() ? 12 : 0;
    return juce::jmax (84, (getWidth() - headerWidth - 8 - bar) / numScenes);
}

int LoopView::rowsTop() const
{
    return controlsHeight + sceneBarHeight;
}

int LoopView::rowY (int row) const
{
    return rowsTop() + row * rowHeight - scrollY;
}

void LoopView::updateScroll()
{
    // cuando hay más pistas de las que entran, la grilla se desliza (rueda del mouse o la barra)
    const int contentH = (int) session.getTracks().size() * rowHeight + 8;
    const int visibleH = juce::jmax (0, getHeight() - rowsTop());
    const bool needs = contentH > visibleH;

    scrollY = juce::jlimit (0, juce::jmax (0, contentH - visibleH), scrollY);

    if (vbar.isVisible() != needs)
        vbar.setVisible (needs);

    vbar.setBounds (getWidth() - 11, rowsTop(), 10, visibleH);
    vbar.setRangeLimits (0.0, (double) contentH, juce::dontSendNotification);
    vbar.setCurrentRange ((double) scrollY, (double) visibleH, juce::dontSendNotification);
}

void LoopView::scrollBarMoved (juce::ScrollBar*, double newStart)
{
    scrollY = juce::roundToInt (newStart);
    repaint();
}

void LoopView::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    scrollY -= juce::roundToInt (w.deltaY * 240.0f);
    updateScroll();
    repaint();
}

juce::Rectangle<int> LoopView::sceneRect (int col) const
{
    return { headerWidth + col * colWidth() + 2, controlsHeight + 4, colWidth() - 6, sceneBarHeight - 8 };
}

juce::Rectangle<int> LoopView::cellRect (int row, int col) const
{
    return { headerWidth + col * colWidth() + 2, rowY (row) + 2, colWidth() - 6, rowHeight - 6 };
}

void LoopView::resized()
{
    auto r = getLocalBounds().removeFromTop (controlsHeight).reduced (10, 7);
    barsLabel.setBounds (r.removeFromLeft (200));

    for (auto* b : { &bars1, &bars2, &bars4, &bars8 })
    {
        b->setBounds (r.removeFromLeft (38));
        r.removeFromLeft (4);
    }

    r.removeFromLeft (16);
    addInstrument.setBounds (r.removeFromLeft (118));
    r.removeFromLeft (6);
    addDrums.setBounds (r.removeFromLeft (94));

    toSong.setBounds (r.removeFromRight (150));
    r.removeFromRight (6);
    stopAll.setBounds (r.removeFromRight (100));
    updateScroll();
}

void LoopView::paintCell (juce::Graphics& g, te::AudioTrack& t, int row, int col)
{
    auto r = cellRect (row, col).toFloat();
    const auto cell = loop.getCell (t, col);
    const auto colour = colourFor (t);
    const bool hover = hoverRow == row && hoverCol == col;
    const bool blink = (juce::Time::getMillisecondCounter() / 300) % 2 == 0;

    if (cell.recording || cell.waitingToRecord)
    {
        g.setColour (theme::record.withAlpha (cell.recording ? 0.35f : (blink ? 0.30f : 0.14f)));
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (theme::record);
        g.drawRoundedRectangle (r, 8.0f, 2.0f);

        if (cell.recording)
        {
            g.fillRoundedRectangle (r.withTrimmedTop (r.getHeight() - 5.0f).withWidth (r.getWidth() * (float) cell.recordProgress), 2.0f);
            g.setColour (juce::Colours::white);
            g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
            g.drawText (u8"Grabando…"_s, r.toNearestInt(), juce::Justification::centred);
        }
        else
        {
            g.setColour (juce::Colours::white);
            g.setFont (juce::FontOptions (13.0f));
            g.drawText (u8"Empieza en el próximo compás"_s, r.reduced (6.0f).toNearestInt(), juce::Justification::centred, true);
        }

        return;
    }

    if (cell.clip == nullptr)
    {
        g.setColour (hover ? theme::panelHi : theme::panel);
        g.fillRoundedRectangle (r, 8.0f);

        if (hover)
        {
            g.setColour (theme::record.withAlpha (0.9f));
            g.fillEllipse (r.getCentreX() - 8.0f, r.getCentreY() - 8.0f, 16.0f, 16.0f);
        }
        else
        {
            g.setColour (theme::line);
            g.fillEllipse (r.getCentreX() - 3.0f, r.getCentreY() - 3.0f, 6.0f, 6.0f);
        }

        return;
    }

    g.setColour (colour.withAlpha (cell.playing ? 0.75f : 0.32f));
    g.fillRoundedRectangle (r, 8.0f);

    if (auto* mc = dynamic_cast<te::MidiClip*> (cell.clip))
        paintMidiPreview (g, *mc, r.reduced (8.0f, 8.0f).withTrimmedLeft (22.0f), juce::Colours::white.withAlpha (cell.playing ? 0.95f : 0.65f));
    else
    {
        g.setColour (juce::Colours::white.withAlpha (0.7f));
        g.setFont (juce::FontOptions (12.0f));
        g.drawText ("audio", r.toNearestInt(), juce::Justification::centred);
    }

    // estado: ▶ (parada) / ■ (sonando)
    juce::Path p;
    const float ix = r.getX() + 9.0f, iy = r.getY() + 9.0f;
    g.setColour (juce::Colours::white);

    if (cell.playing || cell.queued)
        g.fillRect (ix, iy, 10.0f, 10.0f);
    else
        { p.addTriangle (ix, iy, ix, iy + 11.0f, ix + 10.0f, iy + 5.5f); g.fillPath (p); }

    if (cell.playing)
    {
        g.setColour (juce::Colours::white);
        g.drawRoundedRectangle (r, 8.0f, 2.0f);
    }
    else if (cell.queued)
    {
        g.setColour (blink ? juce::Colours::white : colour);
        g.drawRoundedRectangle (r, 8.0f, 2.0f);
    }
    else
    {
        g.setColour (colour);
        g.drawRoundedRectangle (r, 8.0f, hover ? 2.0f : 1.0f);
    }

    if (cell.stopQueued)
    {
        g.setColour (theme::warn);
        g.drawRoundedRectangle (r.reduced (3.0f), 6.0f, 1.5f);
    }
}

void LoopView::paint (juce::Graphics& g)
{
    g.fillAll (theme::background);
    auto tracks = session.getTracks();

    // encabezados de escena
    for (int col = 0; col < numScenes; ++col)
    {
        auto r = sceneRect (col).toFloat();
        bool any = false;

        for (auto* t : tracks)
            any = any || loop.getCell (*t, col).playing;

        g.setColour (any ? theme::good : (hoverRow == -1 && hoverCol == col ? theme::panelHi : theme::panel));
        g.fillRoundedRectangle (r, 7.0f);
        g.setColour (any ? juce::Colours::white : theme::text);
        g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        juce::Path tri;
        tri.addTriangle (r.getX() + 12.0f, r.getCentreY() - 6.0f, r.getX() + 12.0f, r.getCentreY() + 6.0f, r.getX() + 22.0f, r.getCentreY());
        g.fillPath (tri);
        g.drawText ("Escena " + juce::String (col + 1), r.withTrimmedLeft (28.0f).toNearestInt(), juce::Justification::centredLeft);
    }

    if (tracks.empty())
    {
        g.setColour (theme::dim);
        g.setFont (juce::FontOptions (17.0f));
        g.drawFittedText (u8"Enchufá un teclado o agregá una pista con «+ Instrumento» o «+ Batería».\n"_s
                          u8"Después tocá una celda para grabar un loop: arranca en el próximo compás y queda sonando en bucle."_s,
                          getLocalBounds().reduced (80, 140), juce::Justification::centred, 4);
        return;
    }

    // las filas se dibujan solo debajo de los encabezados de escena (al deslizarse no los tapan)
    g.reduceClipRegion (0, rowsTop(), getWidth(), getHeight() - rowsTop());

    for (size_t row = 0; row < tracks.size(); ++row)
    {
        auto* t = tracks[row];
        const int y = rowY ((int) row);

        if (y + rowHeight < rowsTop() || y > getHeight())
            continue;

        const auto colour = colourFor (*t);

        // encabezado de la fila
        auto hr = juce::Rectangle<float> (4.0f, (float) y + 2.0f, headerWidth - 10.0f, rowHeight - 6.0f);
        g.setColour (theme::panel);
        g.fillRoundedRectangle (hr, 8.0f);
        g.setColour (colour);
        g.fillRoundedRectangle (hr.withWidth (6.0f), 3.0f);

        g.setColour (juce::Colours::white);
        g.setFont (juce::FontOptions (15.5f, juce::Font::bold));
        g.drawText (t->getName(), (int) hr.getX() + 16, y + 8, headerWidth - 40, 20, juce::Justification::centredLeft, true);

        g.setColour (colour);
        g.setFont (juce::FontOptions (13.5f));
        g.drawText (session.getTrackInstrumentLabel (*t), (int) hr.getX() + 16, y + 28, headerWidth - 40, 18, juce::Justification::centredLeft, true);

        if (auto* k = session.getKeyboards().findKeyboardFor (t->itemID))
        {
            g.setColour (theme::dim);
            g.setFont (juce::FontOptions (11.5f));
            g.drawText ((kindOf (*t) == TrackKind::drums ? "pads de " : "toca: ") + k->name, (int) hr.getX() + 16, y + 47, headerWidth - 40, 16,
                        juce::Justification::centredLeft, true);
        }

        for (int col = 0; col < numScenes; ++col)
            paintCell (g, *t, (int) row, col);
    }
}

void LoopView::mouseMove (const juce::MouseEvent& e)
{
    int r = -2, c = -2;
    const auto tracks = session.getTracks();

    for (int col = 0; col < numScenes; ++col)
        if (sceneRect (col).contains (e.getPosition()))
        {
            r = -1;
            c = col;
        }

    if (e.y >= rowsTop())
        for (size_t row = 0; row < tracks.size(); ++row)
            for (int col = 0; col < numScenes; ++col)
                if (cellRect ((int) row, col).contains (e.getPosition()))
                {
                    r = (int) row;
                    c = col;
                }

    if (r != hoverRow || c != hoverCol)
    {
        hoverRow = r;
        hoverCol = c;
        repaint();
    }
}

void LoopView::mouseDown (const juce::MouseEvent& e)
{
    const auto tracks = session.getTracks();

    for (int col = 0; col < numScenes; ++col)
        if (sceneRect (col).contains (e.getPosition()))
        {
            loop.launchScene (col);
            return;
        }

    if (e.y < rowsTop())
        return;

    for (size_t row = 0; row < tracks.size(); ++row)
    {
        auto* t = tracks[row];

        // clic en el nombre del instrumento: abre el selector
        const juce::Rectangle<int> instrumentArea (8, rowY ((int) row) + 26, headerWidth - 24, 22);

        if (instrumentArea.contains (e.getPosition()) && kindOf (*t) != TrackKind::audio)
        {
            const auto id = t->itemID;
            InstrumentPicker::show ("Instrumento de " + t->getName(), session.getInstruments(), session.getTrackInstrumentId (*t),
                                    [this, id] (const juce::String& inst)
                                    {
                                        if (auto* tt = session.findTrack (id))
                                            session.setTrackInstrument (*tt, inst);
                                    },
                                    kindOf (*t) == TrackKind::drums ? u8"Baterías"_s : juce::String());
            return;
        }

        for (int col = 0; col < numScenes; ++col)
            if (cellRect ((int) row, col).contains (e.getPosition()))
            {
                if (e.mods.isPopupMenu())
                    cellMenu (*t, col);
                else if (kindOf (*t) == TrackKind::audio && loop.getCell (*t, col).clip == nullptr)
                    cellMenu (*t, col);
                else
                    loop.tapCell (*t, col);

                return;
            }
    }
}

void LoopView::cellMenu (te::AudioTrack& t, int scene)
{
    const auto cell = loop.getCell (t, scene);
    const bool audio = kindOf (t) == TrackKind::audio;
    juce::PopupMenu m;

    if (cell.clip == nullptr)
    {
        m.addItem (1, audio ? u8"Grabar audio acá (micrófono o guitarra)"_s : u8"Grabar un loop acá (tocando el teclado)"_s);

        if (! audio && isDrumTrack (session, t))
            m.addItem (2, u8"Armar un ritmo con pasos…"_s);

        m.addItem (3, u8"Importar un loop de audio…"_s);
    }
    else
    {
        m.addItem (10, cell.playing || cell.queued ? "Parar" : "Lanzar");

        if (! audio && isDrumTrack (session, t) && dynamic_cast<te::MidiClip*> (cell.clip) != nullptr)
            m.addItem (2, u8"Editar el ritmo (pasos)…"_s);

        m.addItem (1, "Volver a grabar esta celda");

        juce::PopupMenu copy;

        for (int i = 0; i < numScenes; ++i)
            if (i != scene)
                copy.addItem (100 + i, "Escena " + juce::String (i + 1));

        m.addSubMenu (u8"Copiar a…"_s, copy);
        m.addSeparator();
        m.addItem (11, "Borrar");
    }

    const auto id = t.itemID;
    m.showMenuAsync ({}, [this, id, scene] (int r)
    {
        auto* tt = session.findTrack (id);

        if (tt == nullptr || r == 0)
            return;

        if (r == 1)       loop.recordCell (*tt, scene);
        else if (r == 2)  StepSequencer::show (session, loop, *tt, scene);
        else if (r == 10) loop.tapCell (*tt, scene);
        else if (r == 11) loop.clearCell (*tt, scene);
        else if (r >= 100) loop.copyCell (*tt, scene, r - 100);
        else if (r == 3)
        {
            auto chooser = std::make_shared<juce::FileChooser> (u8"Elegí un loop de audio"_s, juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this, id, scene, chooser] (const juce::FileChooser& fc)
                                  {
                                      auto f = fc.getResult();

                                      if (f.existsAsFile())
                                          if (auto* t2 = session.findTrack (id))
                                              loop.importAudio (*t2, scene, f);
                                  });
        }
    });
}

void LoopView::songMenu()
{
    juce::PopupMenu m;
    m.addSectionHeader (u8"Pasar a canción: cada escena suena…"_s);
    m.addItem (1, "1 vez");
    m.addItem (2, "2 veces");
    m.addItem (4, "4 veces");
    m.addItem (8, "8 veces");

    m.showMenuAsync ({}, [this] (int r)
    {
        if (r == 0)
            return;

        loop.stopAll();
        session.stop();
        const int total = loop.toSong (r);

        if (total <= 0)
        {
            if (session.onMessage)
                session.onMessage (u8"No hay celdas con loops para pasar a canción."_s);

            return;
        }

        session.rewind();

        if (onSongCreated)
            onSongCreated();
    });
}
} // namespace zapada
