#include "ArrangeView.h"
#include "engine/Text.h"
#include "InstrumentPicker.h"
#include <algorithm>
#include <cmath>

namespace zapada
{
namespace
{
juce::Colour colourOf (te::AudioTrack& t)
{
    auto c = t.getColour();
    return c.isTransparent() || c.getAlpha() == 0 ? theme::accent : c.withAlpha (1.0f);
}

void quantiseClip (Session& session, te::MidiClip& clip, double beats)
{
    auto* um = &session.getEdit().getUndoManager();
    juce::Array<te::MidiNote*> notes = clip.getSequence().getNotes();

    for (auto* n : notes)
    {
        const double start = std::round (n->getStartBeat().inBeats() / beats) * beats;
        n->setStartAndLength (tracktion::BeatPosition::fromBeats (std::max (0.0, start)),
                              tracktion::BeatDuration::fromBeats (std::max (n->getLengthBeats().inBeats(), beats * 0.5)), um);
    }

    session.markDirty();
}
} // namespace

//==============================================================================
// TrackHeader
//==============================================================================
TrackHeader::TrackHeader (Session& s, te::EditItemID id, ArrangeView& a)
    : session (s), trackId (id), arrange (a)
{
    nameLabel.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    nameLabel.setEditable (false, true, false);
    nameLabel.onTextChange = [this]
    {
        if (auto* t = track())
            session.renameTrack (*t, nameLabel.getText());
    };
    addAndMakeVisible (nameLabel);

    instrumentB.onClick = [this]
    {
        auto* t = track();

        if (t == nullptr || kindOf (*t) == TrackKind::audio)
            return;

        const auto kind = kindOf (*t);
        const auto id = t->itemID;
        Session* sp = &session;

        InstrumentPicker::show ("Instrumento de " + t->getName(), session.getInstruments(), session.getTrackInstrumentId (*t),
                                [sp, id] (const juce::String& inst)
                                {
                                    if (auto* tt = sp->findTrack (id))
                                        sp->setTrackInstrument (*tt, inst);
                                },
                                kind == TrackKind::drums ? u8"Baterías"_s : juce::String());
    };
    addAndMakeVisible (instrumentB);

    armB.setClickingTogglesState (true);
    armB.onClick = [this] { armClicked(); };
    armB.setTooltip ("Armar: lo que toques o grabes va a esta pista");
    addAndMakeVisible (armB);

    muteB.setClickingTogglesState (true);
    muteB.onClick = [this] { if (auto* t = track()) { t->setMute (muteB.getToggleState()); session.markDirty(); } };
    soloB.setClickingTogglesState (true);
    soloB.onClick = [this] { if (auto* t = track()) { t->setSolo (soloB.getToggleState()); session.markDirty(); } };
    muteB.setColour (juce::TextButton::buttonOnColourId, theme::warn);
    soloB.setColour (juce::TextButton::buttonOnColourId, theme::good);
    addAndMakeVisible (muteB);
    addAndMakeVisible (soloB);

    monitorB.setClickingTogglesState (true);
    monitorB.setTooltip (u8"Escucharte mientras grabás. Si la interfaz tiene DIRECT MONITOR prendido, dejalo apagado para no oírte doble."_s);
    monitorB.onClick = [this] { if (auto* t = track()) session.setMonitoring (*t, monitorB.getToggleState()); };
    addAndMakeVisible (monitorB);

    autoB.setClickingTogglesState (true);
    autoB.setTooltip (u8"Dibujar una curva de automatización: volumen, paneo, envíos o cualquier parámetro de un efecto"_s);
    autoB.onClick = [this] { arrange.toggleAutomation (trackId); };
    addAndMakeVisible (autoB);

    deleteB.onClick = [this]
    {
        if (auto* t = track())
        {
            const auto id = t->itemID;
            Session* sp = &session;
            juce::MessageManager::callAsync ([sp, id]
            {
                if (auto* tt = sp->findTrack (id))
                    sp->removeTrack (*tt);
            });
        }
    };
    deleteB.setTooltip ("Borrar la pista");
    addAndMakeVisible (deleteB);

    refresh();
}

te::AudioTrack* TrackHeader::track() const    { return session.findTrack (trackId); }

void TrackHeader::armClicked()
{
    auto* t = track();

    if (t == nullptr)
        return;

    session.setArmed (*t, armB.getToggleState());

    // una pista de instrumento recibe lo que toca un teclado: si hay varios, se pregunta cuál
    if (armB.getToggleState() && kindOf (*t) == TrackKind::instrument)
    {
        const auto& kbs = session.getKeyboards().getConnected();

        if (session.getKeyboards().findKeyboardFor (t->itemID) == nullptr && ! kbs.empty())
        {
            if (kbs.size() == 1)
            {
                session.routeKeyboardTo (kbs.front().recordId, *t);
            }
            else
            {
                juce::PopupMenu m;
                m.addSectionHeader (u8"¿Con qué teclado?"_s);
                int i = 1;

                for (auto& k : kbs)
                    m.addItem (i++, k.name);

                const auto id = t->itemID;
                Session* sp = &session;
                m.showMenuAsync ({}, [sp, id] (int r)
                {
                    const auto& list = sp->getKeyboards().getConnected();

                    if (r >= 1 && r <= (int) list.size())
                        if (auto* tt = sp->findTrack (id))
                            sp->routeKeyboardTo (list[(size_t) (r - 1)].recordId, *tt);
                });
            }
        }
    }
}

void TrackHeader::refresh()
{
    auto* t = track();

    if (t == nullptr)
        return;

    const auto kind = kindOf (*t);

    if (! nameLabel.isBeingEdited() && nameLabel.getText() != t->getName())
        nameLabel.setText (t->getName(), juce::dontSendNotification);

    const auto label = session.getTrackInstrumentLabel (*t);

    if (instrumentB.getButtonText() != label)
        instrumentB.setButtonText (label);

    armB.setToggleState (session.isArmed (*t), juce::dontSendNotification);
    muteB.setToggleState (t->isMuted (false), juce::dontSendNotification);
    soloB.setToggleState (t->isSolo (false), juce::dontSendNotification);
    monitorB.setToggleState (session.isMonitoring (*t), juce::dontSendNotification);
    monitorB.setVisible (kind == TrackKind::audio);
    autoB.setToggleState (arrange.isAutomationShown (trackId), juce::dontSendNotification);
    deleteB.setVisible (kind != TrackKind::keyboard);
    instrumentB.setEnabled (kind != TrackKind::audio);

    juce::String f;

    if (auto* k = session.getKeyboards().findKeyboardFor (t->itemID))
        f = (kind == TrackKind::drums ? "pads de " : "teclado: ") + k->name;

    if (f != feeder)
    {
        feeder = f;
        repaint();
    }
}

void TrackHeader::paint (juce::Graphics& g)
{
    auto* t = track();
    auto r = getLocalBounds().toFloat().reduced (2.0f, 2.0f);
    g.setColour (theme::panel);
    g.fillRoundedRectangle (r, 8.0f);

    if (t != nullptr)
    {
        g.setColour (colourOf (*t));
        g.fillRoundedRectangle (r.withWidth (6.0f), 3.0f);
    }

    // "teclado: …" va en el renglón de los botones, en el hueco entre S y Auto (nunca debajo de ellos)
    if (feeder.isNotEmpty() && ! monitorB.isVisible())
    {
        const int x = soloB.getRight() + 8;
        const int w = autoB.getX() - 6 - x;

        if (w > 30)
        {
            g.setColour (theme::dim);
            g.setFont (juce::FontOptions (11.5f));
            g.drawText (feeder, x, soloB.getY(), w, soloB.getHeight(), juce::Justification::centredLeft, true);
        }
    }
}

void TrackHeader::resized()
{
    auto r = getLocalBounds().reduced (14, 7);
    auto top = r.removeFromTop (24);
    deleteB.setBounds (top.removeFromRight (24));
    nameLabel.setBounds (top);

    r.removeFromTop (3);
    instrumentB.setBounds (r.removeFromTop (26));
    r.removeFromTop (5);

    auto row = r.removeFromTop (24);
    armB.setBounds (row.removeFromLeft (26));
    row.removeFromLeft (4);
    muteB.setBounds (row.removeFromLeft (30));
    row.removeFromLeft (4);
    soloB.setBounds (row.removeFromLeft (30));
    row.removeFromLeft (6);
    autoB.setBounds (row.removeFromRight (46));
    monitorB.setBounds (row.removeFromLeft (80));
}

void TrackHeader::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (e.y < 34)
        nameLabel.showEditor();
}

//==============================================================================
// ClipLane
//==============================================================================
ClipLane::ClipLane (Session& s, te::EditItemID id, ArrangeView& a)
    : session (s), trackId (id), arrange (a)
{
}

te::AudioTrack* ClipLane::track() const    { return session.findTrack (trackId); }

te::Clip* ClipLane::clipAt (juce::Point<int> p) const
{
    if (auto* t = track())
    {
        const double time = arrange.xToTime ((double) p.x);

        for (auto* c : t->getClips())
            if (time >= c->getPosition().getStart().inSeconds() && time <= c->getPosition().getEnd().inSeconds())
                return c;
    }

    return nullptr;
}

void ClipLane::paint (juce::Graphics& g)
{
    auto* t = track();

    if (t == nullptr)
        return;

    auto bounds = getLocalBounds();
    g.setColour (theme::background.brighter (0.03f));
    g.fillRect (bounds);

    // grilla de compases y tiempos
    const double bar = session.getBarSeconds();
    const double beat = bar / 4.0;
    const double t0 = arrange.xToTime (0.0), t1 = arrange.xToTime ((double) getWidth());

    if (arrange.getPixelsPerSecond() * beat > 14.0)
    {
        g.setColour (theme::line.withAlpha (0.35f));

        for (double b = std::floor (t0 / beat) * beat; b < t1; b += beat)
            g.fillRect ((float) arrange.timeToX (b), 0.0f, 1.0f, (float) getHeight());
    }

    for (double b = std::floor (t0 / bar) * bar; b < t1; b += bar)
    {
        g.setColour (theme::line);
        g.fillRect ((float) arrange.timeToX (b), 0.0f, 1.0f, (float) getHeight());
    }

    g.setColour (theme::line);
    g.fillRect (0, getHeight() - 1, getWidth(), 1);

    const auto colour = colourOf (*t);

    for (auto* c : t->getClips())
    {
        const double s = c->getPosition().getStart().inSeconds();
        const double e = c->getPosition().getEnd().inSeconds();

        if (e < t0 || s > t1)
            continue;

        const float x1 = (float) arrange.timeToX (s), x2 = (float) arrange.timeToX (e);
        juce::Rectangle<float> cr (x1 + 0.5f, 6.0f, std::max (3.0f, x2 - x1 - 1.0f), (float) getHeight() - 13.0f);
        const bool sel = arrange.getSelectedClip() == c;

        g.setColour (colour.withAlpha (sel ? 0.55f : 0.34f));
        g.fillRoundedRectangle (cr, 6.0f);
        g.setColour (sel ? juce::Colours::white : colour);
        g.drawRoundedRectangle (cr, 6.0f, sel ? 2.0f : 1.2f);

        auto inner = cr.reduced (4.0f, 4.0f);
        inner.removeFromTop (14.0f);

        g.saveState();
        g.reduceClipRegion (cr.toNearestInt());

        if (auto* mc = dynamic_cast<te::MidiClip*> (c))
        {
            paintMidiPreview (g, *mc, inner, juce::Colours::white.withAlpha (0.9f));
        }
        else if (auto* wc = dynamic_cast<te::WaveAudioClip*> (c))
        {
            const auto file = wc->getAudioFile().getFile();

            if (file.existsAsFile())
            {
                auto& thumb = arrange.getThumbnail (file);
                const double offset = wc->getPosition().getOffset().inSeconds();
                g.setColour (juce::Colours::white.withAlpha (0.85f));
                thumb.drawChannel (g, inner.toNearestInt(), offset, offset + (e - s), 0, 1.0f);
            }
        }

        g.setColour (juce::Colours::white);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (c->getName(), (int) cr.getX() + 6, (int) cr.getY() + 2, (int) cr.getWidth() - 10, 14,
                    juce::Justification::centredLeft, true);
        g.restoreState();
    }
}

void ClipLane::mouseMove (const juce::MouseEvent& e)
{
    bool edge = false;

    if (auto* c = clipAt (e.getPosition()))
        edge = std::abs (arrange.timeToX (c->getPosition().getEnd().inSeconds()) - e.x) < 7.0;

    setMouseCursor (edge ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
}

void ClipLane::mouseDown (const juce::MouseEvent& e)
{
    arrange.grabKeyboardFocus();
    drag = Drag::none;
    dragged = nullptr;

    auto* c = clipAt (e.getPosition());
    arrange.selectClip (c);

    if (c == nullptr)
    {
        if (e.mods.isLeftButtonDown())
            session.setPositionSeconds (arrange.snap (arrange.xToTime ((double) e.x)));

        return;
    }

    if (e.mods.isPopupMenu())
    {
        showClipMenu (*c);
        return;
    }

    dragged = c;
    dragOrigStart = c->getPosition().getStart().inSeconds();
    dragOrigEnd = c->getPosition().getEnd().inSeconds();
    dragTrackNow = track();
    drag = std::abs (arrange.timeToX (dragOrigEnd) - e.x) < 7.0 ? Drag::resize : Drag::move;
}

void ClipLane::mouseDrag (const juce::MouseEvent& e)
{
    if (dragged == nullptr || drag == Drag::none)
        return;

    const double dt = (double) e.getDistanceFromDragStartX() / arrange.getPixelsPerSecond();

    if (drag == Drag::move)
    {
        const double start = std::max (0.0, arrange.snap (dragOrigStart + dt));
        dragged->setStart (session.toTime (start), false, true);

        // arrastrar hacia otra pista del mismo tipo la cambia de pista
        if (auto* other = arrange.trackAtScreenY (e.getScreenY()); other != nullptr && other != dragTrackNow)
            if (isMidiTrack (*other) == isMidiTrack (*dragTrackNow) && (kindOf (*other) == TrackKind::audio) == (kindOf (*dragTrackNow) == TrackKind::audio))
            {
                dragged->moveTo (*other);
                dragTrackNow = other;
            }
    }
    else
    {
        const double end = std::max (dragOrigStart + session.getBarSeconds() / 16.0, arrange.snap (dragOrigEnd + dt));
        dragged->setEnd (session.toTime (end), true);
    }

    arrange.repaintLanes();
}

void ClipLane::mouseUp (const juce::MouseEvent&)
{
    if (dragged != nullptr && drag != Drag::none)
        session.markDirty();

    drag = Drag::none;
    dragged = nullptr;
    arrange.repaintLanes();
}

void ClipLane::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (auto* c = clipAt (e.getPosition()))
        if (auto* mc = dynamic_cast<te::MidiClip*> (c))
            if (arrange.onEditMidiClip)
                arrange.onEditMidiClip (*mc);
}

void ClipLane::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (e.mods.isCommandDown() || e.mods.isCtrlDown())
        arrange.zoomAt ((double) e.x, std::pow (1.25, (double) w.deltaY * 3.0));
    else if (e.mods.isShiftDown() || std::abs (w.deltaX) > std::abs (w.deltaY))
        arrange.scrollBy (-(double) (std::abs (w.deltaX) > 0 ? w.deltaX : w.deltaY) * 220.0 / arrange.getPixelsPerSecond());
    else
        Component::mouseWheelMove (e, w);
}

void ClipLane::showClipMenu (te::Clip& clip)
{
    juce::PopupMenu m;
    m.addItem (1, "Dividir en el cursor");
    m.addItem (2, "Duplicar");
    m.addItem (3, "Borrar");

    const bool midi = dynamic_cast<te::MidiClip*> (&clip) != nullptr;

    if (midi)
    {
        m.addSeparator();
        m.addItem (4, "Abrir en el piano roll");
        m.addItem (5, "Cuantizar notas a corcheas");
        m.addItem (6, "Cuantizar notas a semicorcheas");
    }

    te::Clip::Ptr keep (&clip);
    Session* sp = &session;
    ArrangeView* av = &arrange;
    const auto tid = trackId;
    m.showMenuAsync ({}, [sp, av, tid, keep, midi] (int r)
    {
        auto* c = keep.get();
        auto* t = sp->findTrack (tid);

        if (c == nullptr || t == nullptr)
            return;

        auto& session = *sp;
        auto& arrange = *av;

        if (r == 1)
        {
            const double pos = session.getPositionSeconds();

            if (pos > c->getPosition().getStart().inSeconds() && pos < c->getPosition().getEnd().inSeconds())
                t->splitClip (*c, session.toTime (pos));
        }
        else if (r == 2)
        {
            te::duplicateClip (*c);
        }
        else if (r == 3)
        {
            arrange.selectClip (nullptr);
            c->removeFromParent();
        }
        else if (midi && r == 4)
        {
            if (arrange.onEditMidiClip)
                arrange.onEditMidiClip (*dynamic_cast<te::MidiClip*> (c));
        }
        else if (midi && (r == 5 || r == 6))
        {
            quantiseClip (session, *dynamic_cast<te::MidiClip*> (c), r == 5 ? 0.5 : 0.25);
        }

        session.markDirty();
        arrange.repaintLanes();
    });
}

//==============================================================================
// TimeRuler
//==============================================================================
void TimeRuler::paint (juce::Graphics& g)
{
    g.fillAll (theme::panel);
    g.setColour (theme::line);
    g.fillRect (0, getHeight() - 1, getWidth(), 1);

    auto& session = arrange.session;
    const double bar = session.getBarSeconds();
    const double t0 = arrange.xToTime (0.0), t1 = arrange.xToTime ((double) getWidth());
    const double pxBar = arrange.getPixelsPerSecond() * bar;
    const int step = pxBar < 26 ? 8 : pxBar < 52 ? 4 : pxBar < 90 ? 2 : 1;

    if (session.isLooping())
    {
        const auto lr = session.getEdit().getTransport().getLoopRange();
        const float x1 = (float) arrange.timeToX (lr.getStart().inSeconds()), x2 = (float) arrange.timeToX (lr.getEnd().inSeconds());
        g.setColour (theme::accent.withAlpha (0.35f));
        g.fillRect (x1, 0.0f, x2 - x1, (float) getHeight());
    }

    g.setFont (juce::FontOptions (12.0f));

    for (int i = (int) std::floor (t0 / bar); i * bar < t1; ++i)
    {
        if (i < 0)
            continue;

        const float x = (float) arrange.timeToX (i * bar);
        g.setColour (theme::dim);
        g.fillRect (x, (float) getHeight() - 9.0f, 1.0f, 9.0f);

        if (i % step == 0)
            g.drawText (juce::String (i + 1), (int) x + 4, 4, 40, 16, juce::Justification::centredLeft);
    }
}

void TimeRuler::mouseDown (const juce::MouseEvent& e)
{
    dragStartSeconds = arrange.snap (arrange.xToTime ((double) e.x));
}

void TimeRuler::mouseDrag (const juce::MouseEvent& e)
{
    if (e.getDistanceFromDragStart() < 6)
        return;

    const double a = dragStartSeconds, b = arrange.snap (arrange.xToTime ((double) e.x));
    arrange.session.setLoopRangeSeconds (std::max (0.0, std::min (a, b)), std::max (a, b) + 1.0e-3);
    arrange.session.setLooping (true);
    repaint();
}

void TimeRuler::mouseUp (const juce::MouseEvent& e)
{
    // el clic simple (sin arrastrar) mueve el cursor
    if (e.getDistanceFromDragStart() < 6)
        arrange.session.setPositionSeconds (std::max (0.0, dragStartSeconds));
}

void TimeRuler::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (e.mods.isCommandDown() || e.mods.isCtrlDown())
        arrange.zoomAt ((double) e.x, std::pow (1.25, (double) w.deltaY * 3.0));
    else
        arrange.scrollBy (-(double) (std::abs (w.deltaX) > 0 ? w.deltaX : w.deltaY) * 220.0 / arrange.getPixelsPerSecond());
}


//==============================================================================
// ArrangeView
//==============================================================================
void ArrangeView::Playhead::paint (juce::Graphics& g)
{
    const double x = owner.timeToX (owner.session.getPositionSeconds()) + headerWidth;

    if (x < headerWidth || x > getWidth())
        return;

    g.setColour (juce::Colours::white);
    g.fillRect ((float) x - 0.5f, 0.0f, 1.5f, (float) getHeight());
    juce::Path tri;
    tri.addTriangle ((float) x - 6.0f, 0.0f, (float) x + 7.0f, 0.0f, (float) x + 0.5f, 10.0f);
    g.fillPath (tri);
}

ArrangeView::ArrangeView (Session& s)
    : session (s)
{
    formats.registerBasicFormats();
    setWantsKeyboardFocus (true);

    addAndMakeVisible (ruler);
    addAndMakeVisible (viewport);
    viewport.setViewedComponent (&rows, false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (10);
    addAndMakeVisible (hScroll);
    hScroll.addListener (this);
    hScroll.setAutoHide (false);
    addAndMakeVisible (playheadView);

    rebuild();
}

ArrangeView::~ArrangeView()
{
    hScroll.removeListener (this);

    for (auto& [path, thumb] : thumbs)
        thumb->removeChangeListener (this);
}

double ArrangeView::snap (double seconds) const
{
    const double beat = session.getBarSeconds() / 4.0;
    return std::round (seconds / beat) * beat;
}

void ArrangeView::selectClip (te::Clip* c)
{
    if (selected.get() == c)
        return;

    selected = c;
    repaintLanes();

    if (onSelectionChanged)
        onSelectionChanged();
}

double ArrangeView::getProjectEnd() const
{
    double end = 0.0;

    for (auto* t : session.getTracks())
        for (auto* c : t->getClips())
            end = std::max (end, c->getPosition().getEnd().inSeconds());

    return end;
}

juce::AudioThumbnail& ArrangeView::getThumbnail (const juce::File& f)
{
    auto it = thumbs.find (f.getFullPathName());

    if (it == thumbs.end())
    {
        auto thumb = std::make_unique<juce::AudioThumbnail> (256, formats, thumbCache);
        thumb->setSource (new juce::FileInputSource (f));
        thumb->addChangeListener (this);
        it = thumbs.emplace (f.getFullPathName(), std::move (thumb)).first;
    }

    return *it->second;
}

void ArrangeView::changeListenerCallback (juce::ChangeBroadcaster*)
{
    repaintLanes();
}

void ArrangeView::repaintLanes()
{
    for (auto* l : lanes)
        l->repaint();

    for (auto* l : autoLanes)
        l->repaint();

    ruler.repaint();
}

void ArrangeView::rebuild()
{
    // si el clip seleccionado ya no existe, se suelta
    if (selected != nullptr && selected->getTrack() == nullptr)
        selected = nullptr;

    headers.clear();
    lanes.clear();
    autoHeaders.clear();
    autoLanes.clear();
    rowPairs.clear();

    for (auto* t : session.getTracks())
    {
        headers.add (new TrackHeader (session, t->itemID, *this));
        lanes.add (new ClipLane (session, t->itemID, *this));
        rows.addAndMakeVisible (headers.getLast());
        rows.addAndMakeVisible (lanes.getLast());
        rowPairs.push_back ({ headers.getLast(), lanes.getLast(), rowHeight });

        auto it = std::find_if (autoRows.begin(), autoRows.end(), [&] (const AutoRow& r) { return r.track == t->itemID; });

        if (it == autoRows.end())
            continue;

        auto targets = session.getAutomationTargets (*t);
        juce::StringArray labels;

        for (auto& tg : targets)
            labels.add (tg.label);

        it->targetIndex = juce::jlimit (0, (int) targets.size() - 1, it->targetIndex);
        auto param = targets[(size_t) it->targetIndex].resolve();
        const auto colour = t->getColour().getAlpha() == 0 ? theme::accent : t->getColour().withAlpha (1.0f);

        autoHeaders.add (new AutomationHeader (session, t->itemID, *this, labels, it->targetIndex));
        autoLanes.add (new AutomationLane (session, t->itemID, *this, param, colour));
        rows.addAndMakeVisible (autoHeaders.getLast());
        rows.addAndMakeVisible (autoLanes.getLast());
        rowPairs.push_back ({ autoHeaders.getLast(), autoLanes.getLast(), automationHeight });
    }

    layoutRows();
    updateScrollBar();
    repaint();
}

void ArrangeView::releaseEdit()
{
    selected = nullptr;
    autoRows.clear();
    autoLanes.clear();
    autoHeaders.clear();
    lanes.clear();
    headers.clear();
    rowPairs.clear();
}

void ArrangeView::clearAutomationCurve (te::EditItemID track)
{
    for (auto* l : autoLanes)
        if (l->getTrackId() == track)
            l->clearCurve();
}

bool ArrangeView::isAutomationShown (te::EditItemID track) const
{
    return std::any_of (autoRows.begin(), autoRows.end(), [&] (const AutoRow& r) { return r.track == track; });
}

void ArrangeView::showAutomation (te::EditItemID track, int targetIndex)
{
    bool found = false;

    for (auto& r : autoRows)
        if (r.track == track)
        {
            r.targetIndex = targetIndex;
            found = true;
        }

    if (! found)
        autoRows.push_back ({ track, targetIndex });

    juce::MessageManager::callAsync ([this] { rebuild(); });
}

void ArrangeView::hideAutomation (te::EditItemID track)
{
    autoRows.erase (std::remove_if (autoRows.begin(), autoRows.end(), [&] (const AutoRow& r) { return r.track == track; }), autoRows.end());
    juce::MessageManager::callAsync ([this] { rebuild(); });
}

void ArrangeView::toggleAutomation (te::EditItemID track)
{
    if (isAutomationShown (track))
        hideAutomation (track);
    else
        showAutomation (track, 0);
}

void ArrangeView::setAutomationTarget (te::EditItemID track, int targetIndex)
{
    showAutomation (track, targetIndex);
}

void ArrangeView::layoutRows()
{
    const int w = std::max (200, viewport.getMaximumVisibleWidth());
    int total = 0;

    for (auto& rp : rowPairs)
        total += rp.height;

    rows.setSize (w, std::max (viewport.getHeight(), total + 8));
    int y = 0;

    for (auto& rp : rowPairs)
    {
        rp.header->setBounds (0, y, headerWidth, rp.height);
        rp.body->setBounds (headerWidth, y, w - headerWidth, rp.height);
        y += rp.height;
    }
}

int ArrangeView::laneIndexAtY (int y) const
{
    return (y + viewport.getViewPositionY()) / rowHeight;
}

te::AudioTrack* ArrangeView::trackAtScreenY (int screenY) const
{
    const auto local = rows.getLocalPoint (nullptr, juce::Point<int> (0, screenY));

    for (auto* l : lanes)
        if (local.y >= l->getY() && local.y < l->getBottom())
            return session.findTrack (l->getTrackId());

    return nullptr;
}

void ArrangeView::updateScrollBar()
{
    const double visible = std::max (1.0, (double) (getWidth() - headerWidth - 12) / pps);
    const double total = std::max (visible + 30.0, std::max (60.0, getProjectEnd() + 30.0));
    hScroll.setRangeLimits (0.0, total);
    hScroll.setCurrentRange (viewStart, visible);
}

void ArrangeView::scrollBarMoved (juce::ScrollBar*, double newRangeStart)
{
    viewStart = std::max (0.0, newRangeStart);
    repaintLanes();
    playheadView.repaint();
}

void ArrangeView::scrollBy (double seconds)
{
    viewStart = std::max (0.0, viewStart + seconds);
    updateScrollBar();
    repaintLanes();
    playheadView.repaint();
}

void ArrangeView::zoomAt (double xInLane, double factor)
{
    const double timeAtCursor = xToTime (xInLane);
    pps = juce::jlimit (6.0, 600.0, pps * factor);
    viewStart = std::max (0.0, timeAtCursor - xInLane / pps);
    updateScrollBar();
    repaintLanes();
    playheadView.repaint();
}

void ArrangeView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (e.mods.isCommandDown() || e.mods.isCtrlDown())
        zoomAt ((double) (e.x - headerWidth), std::pow (1.25, (double) w.deltaY * 3.0));
}

void ArrangeView::paint (juce::Graphics& g)
{
    g.fillAll (theme::background);

    if (headers.isEmpty())
    {
        g.setColour (theme::dim);
        g.setFont (juce::FontOptions (17.0f));
        g.drawFittedText (u8"Todavía no hay pistas. Tocá un teclado, o agregá una con «+ Instrumento» o «+ Audio».\n"_s
                          u8"También podés arrastrar un archivo de audio hasta acá."_s,
                          getLocalBounds().reduced (60, 40), juce::Justification::centred, 3);
    }
}

void ArrangeView::resized()
{
    auto r = getLocalBounds();
    ruler.setBounds (headerWidth, 0, r.getWidth() - headerWidth, rulerHeight);
    hScroll.setBounds (headerWidth, r.getHeight() - 12, r.getWidth() - headerWidth - 10, 12);
    viewport.setBounds (0, rulerHeight, r.getWidth(), r.getHeight() - rulerHeight - 12);
    playheadView.setBounds (0, 0, r.getWidth(), r.getHeight() - 12);
    layoutRows();
    updateScrollBar();
}

void ArrangeView::refresh()
{
    for (auto* h : headers)
        h->refresh();

    // el cursor se mueve y la vista lo sigue si se sale por la derecha
    if (session.isPlaying())
    {
        const double pos = session.getPositionSeconds();
        const double visible = (double) (getWidth() - headerWidth) / pps;

        if (pos > viewStart + visible * 0.96 || pos < viewStart - 0.001)
            scrollBy (pos - viewStart - (pos < viewStart ? 0.0 : 0.04 * visible));
    }

    const double x = timeToX (session.getPositionSeconds());

    if (std::abs (x - lastPlayheadX) > 0.4)
    {
        lastPlayheadX = x;
        playheadView.repaint();
    }

    if (session.isRecording() || session.isPlaying())
        ruler.repaint();
}

bool ArrangeView::keyPressed (const juce::KeyPress& k)
{
    auto* c = selected.get();

    if (c == nullptr)
        return false;

    if (k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey)
    {
        selected = nullptr;
        c->removeFromParent();
        session.markDirty();
        repaintLanes();

        if (onSelectionChanged)
            onSelectionChanged();

        return true;
    }

    if (k.getModifiers().isCommandDown() && k.getKeyCode() == 'D')
    {
        te::duplicateClip (*c);
        session.markDirty();
        repaintLanes();
        return true;
    }

    if (k.getKeyCode() == 'S' && ! k.getModifiers().isAnyModifierKeyDown())
    {
        const double pos = session.getPositionSeconds();

        if (auto* t = dynamic_cast<te::AudioTrack*> (c->getTrack()))
            if (pos > c->getPosition().getStart().inSeconds() && pos < c->getPosition().getEnd().inSeconds())
            {
                t->splitClip (*c, session.toTime (pos));
                session.markDirty();
                repaintLanes();
            }

        return true;
    }

    return false;
}

//==============================================================================
bool ArrangeView::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;mp3;ogg;m4a"))
            return true;

    return false;
}

void ArrangeView::filesDropped (const juce::StringArray& files, int x, int y)
{
    const double at = std::max (0.0, snap (xToTime ((double) (x - headerWidth))));
    auto* under = trackAtScreenY (localPointToGlobal (juce::Point<int> (x, y)).y);

    for (auto& path : files)
    {
        juce::File f (path);

        if (! f.hasFileExtension ("wav;aif;aiff;flac;mp3;ogg;m4a"))
            continue;

        te::AudioFile af (session.getEngine(), f);
        const double len = af.getLength();

        if (len <= 0.0)
            continue;

        auto* t = under != nullptr && kindOf (*under) == TrackKind::audio ? under : session.addAudioTrack (0);

        if (t == nullptr)
            continue;

        if (t != under)
            t->setName (f.getFileNameWithoutExtension());

        te::insertWaveClip (*t, f.getFileNameWithoutExtension(), f,
                            te::ClipPosition { { session.toTime (at), tracktion::TimeDuration::fromSeconds (len) } },
                            te::DeleteExistingClips::no);
    }

    session.markDirty();
    rebuild();
}
} // namespace zapada
