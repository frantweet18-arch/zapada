#include "LoopController.h"
#include "engine/Text.h"
#include <algorithm>
#include <cmath>

namespace zapada
{
namespace
{
//==============================================================================
// Posición de lanzamiento: el próximo punto de la grilla (por defecto, el próximo compás).
// Es la misma cuenta que usa el demo del lanzador de Tracktion.
tracktion::BeatDuration getLaunchOffset (const te::LaunchQuantisation& lq, tracktion::BeatPosition pos,
                                  std::optional<tracktion::BeatRange> loopRange)
{
    tracktion::BeatPosition quantisedPos = pos;

    for (;;)
    {
        quantisedPos = lq.getNext (quantisedPos);

        if (quantisedPos >= tracktion::BeatPosition::fromBeats (0.0))
            break;

        quantisedPos = quantisedPos + tracktion::BeatDuration::fromBeats (0.001);
    }

    if (! loopRange || quantisedPos < loopRange->getEnd())
        return quantisedPos - pos;

    quantisedPos = lq.getNext (loopRange->getStart());

    if (! loopRange->contains (quantisedPos))
        quantisedPos = loopRange->getStart();

    if (loopRange->contains (pos))
        return (loopRange->getEnd() - pos) + (quantisedPos - loopRange->getStart());

    return quantisedPos - pos;
}

te::MonotonicBeat getLaunchPosition (te::Edit& e)
{
    auto epc = e.getTransport().getCurrentPlaybackContext();

    if (epc == nullptr)
        return {};

    auto syncPoint = epc->getSyncPoint();

    if (! syncPoint)
        return {};

    auto& t = e.getTransport();
    auto& ts = e.tempoSequence;
    const auto offset = getLaunchOffset (e.getLaunchQuantisation(), syncPoint->beat,
                                         t.looping.get() ? std::optional (ts.toBeats (t.getLoopRange()))
                                                         : std::nullopt);

    return { syncPoint->monotonicBeat.v + offset };
}
} // namespace

//==============================================================================
LoopController::LoopController (Session& s)
    : session (s), recorder (std::make_unique<AudioLoopRecorder> (s))
{
    startTimerHz (60);
}

LoopController::~LoopController()
{
    stopTimer();
}

te::ClipSlot* LoopController::getSlot (te::AudioTrack& t, int scene)
{
    t.getClipSlotList().ensureNumberOfSlots (numScenes);
    auto slots = t.getClipSlotList().getClipSlots();
    return juce::isPositiveAndBelow (scene, slots.size()) ? slots[scene] : nullptr;
}

LoopController::CellInfo LoopController::getCell (te::AudioTrack& t, int scene)
{
    CellInfo info;

    if (auto* slot = getSlot (t, scene))
    {
        info.clip = slot->getClip();

        if (info.clip != nullptr)
            if (auto lh = info.clip->getLaunchHandle())
            {
                info.playing = lh->getPlayingStatus() == te::LaunchHandle::PlayState::playing;

                if (auto q = lh->getQueuedStatus())
                {
                    info.queued = *q == te::LaunchHandle::QueueState::playQueued;
                    info.stopQueued = *q == te::LaunchHandle::QueueState::stopQueued;
                }
            }
    }

    if (rec.active && rec.track == t.itemID && rec.scene == scene)
    {
        const double pos = session.getPositionSeconds();
        info.recording = pos >= rec.startSeconds;
        info.waitingToRecord = ! info.recording;
        info.recordProgress = juce::jlimit (0.0, 1.0, (pos - rec.startSeconds) / (rec.endSeconds - rec.startSeconds));
    }

    return info;
}

//==============================================================================
void LoopController::launchClip (te::Clip& c)
{
    auto& edit = c.edit;
    auto& tc = edit.getTransport();
    const bool wasPlaying = tc.isPlaying();

    if (! wasPlaying)
    {
        tc.setPosition (tracktion::TimePosition::fromSeconds (session.quantiseBarFloor (tc.getPosition().inSeconds())));

        if (auto* epc = tc.getCurrentPlaybackContext())
            epc->blockUntilSyncPointChange();
    }

    // en cada pista suena una celda a la vez: las otras paran cuando empieza esta
    if (auto* at = dynamic_cast<te::AudioTrack*> (c.getTrack()))
        for (auto* slot : at->getClipSlotList().getClipSlots())
            if (slot != nullptr)
                if (auto* other = slot->getClip(); other != nullptr && other != &c)
                    stopClip (*other);

    if (auto lh = c.getLaunchHandle())
        lh->play (getLaunchPosition (edit));

    if (! wasPlaying)
        tc.play (false);

    if (onChanged)
        onChanged();
}

void LoopController::stopClip (te::Clip& c)
{
    if (auto lh = c.getLaunchHandle())
        lh->stop (c.edit.getTransport().isPlaying() ? std::make_optional (getLaunchPosition (c.edit)) : std::nullopt);
}

void LoopController::tapCell (te::AudioTrack& t, int scene)
{
    auto cell = getCell (t, scene);

    if (cell.recording || cell.waitingToRecord)
    {
        cancelRecording();
        return;
    }

    if (cell.clip == nullptr)
    {
        recordCell (t, scene);
        return;
    }

    if (cell.playing || cell.queued)
        stopClip (*cell.clip);
    else
        launchClip (*cell.clip);

    if (onChanged)
        onChanged();
}

void LoopController::launchScene (int scene)
{
    bool any = false;

    for (auto* t : session.getTracks())
    {
        auto* slot = getSlot (*t, scene);

        if (slot == nullptr)
            continue;

        if (auto* c = slot->getClip())
        {
            launchClip (*c);
            any = true;
        }
        else
        {
            // las pistas que no tienen nada en esta escena se callan
            for (auto* other : t->getClipSlotList().getClipSlots())
                if (other != nullptr)
                    if (auto* oc = other->getClip())
                        stopClip (*oc);
        }
    }

    juce::ignoreUnused (any);

    if (onChanged)
        onChanged();
}

void LoopController::stopAll()
{
    cancelRecording();

    for (auto* t : session.getTracks())
        for (auto* slot : t->getClipSlotList().getClipSlots())
            if (slot != nullptr)
                if (auto* c = slot->getClip())
                    stopClip (*c);

    if (onChanged)
        onChanged();
}

//==============================================================================
void LoopController::recordCell (te::AudioTrack& t, int scene)
{
    cancelRecording();

    const bool audio = kindOf (t) == TrackKind::audio;

    if (audio && ! session.hasAudioInput())
    {
        if (session.onMessage)
            session.onMessage (u8"No se encontró ninguna entrada de audio. Revisá la interfaz en Ajustes."_s);

        return;
    }

    // alguien tiene que estar tocando en esta pista
    auto& keyboards = session.getKeyboards();

    if (! audio && keyboards.findKeyboardFor (t.itemID) == nullptr)
    {
        const auto& connected = keyboards.getConnected();

        if (connected.empty() || kindOf (t) == TrackKind::drums)
        {
            if (session.onMessage)
                session.onMessage (connected.empty() ? u8"Enchufá un teclado MIDI para grabar."_s
                                                       : u8"Los pads de un teclado tocan su pista de batería; para otra batería usá el secuenciador de pasos."_s);
            return;
        }

        session.routeKeyboardTo (connected.front().recordId, t);
    }

    const double bar = session.getBarSeconds();
    const double pos = session.getPositionSeconds();
    double start;

    if (session.isPlaying())
    {
        start = session.quantiseBarCeil (pos + (audio ? 0.45 : 0.12));
    }
    else
    {
        // arranca desde el comienzo del compás actual y deja un compás de preparación
        const double base = session.quantiseBarFloor (pos);
        session.setPositionSeconds (base);
        session.play();
        start = base + bar;
    }

    rec.active = true;
    rec.track = t.itemID;
    rec.scene = scene;
    rec.numBars = bars;
    rec.startSeconds = start;
    rec.endSeconds = start + bar * bars;
    rec.audio = audio;

    if (! session.isMetronomeOn())
        session.setMetronome (true);

    if (audio)
    {
        if (! recorder->start ((int) t.state[tags::input], rec.startSeconds, rec.endSeconds))
        {
            rec.active = false;

            if (session.onMessage)
                session.onMessage (u8"No se pudo abrir la entrada de audio."_s);

            return;
        }
    }
    else
    {
        session.getCapture().start();
    }

    if (onChanged)
        onChanged();
}

void LoopController::cancelRecording()
{
    if (! rec.active)
        return;

    rec.active = false;

    if (rec.audio)
    {
        recorder->cancel();
    }
    else
    {
        session.getCapture().stop();
        session.getCapture().takeEvents();
    }

    if (onChanged)
        onChanged();
}

void LoopController::finishAudioRecording()
{
    auto* track = session.findTrack (rec.track);
    juce::AudioBuffer<float> captured;
    rec.active = false;

    if (track == nullptr || ! recorder->takeResult (captured))
    {
        if (onChanged)
            onChanged();

        return;
    }

    // el audio se guarda dentro de la carpeta del proyecto
    auto dir = session.getProjectFile().getParentDirectory().getChildFile ("Loops");
    dir.createDirectory();
    const auto name = juce::File::createLegalFileName (track->getName()) + "-escena" + juce::String (rec.scene + 1)
                      + "-" + juce::Time::getCurrentTime().formatted ("%H%M%S") + ".wav";
    auto file = dir.getChildFile (name);

    {
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (new juce::FileOutputStream (file), recorder->getSampleRate(),
                                                                                1, 24, {}, 0));

        if (writer == nullptr)
        {
            if (session.onMessage)
                session.onMessage (u8"No se pudo guardar el audio grabado."_s);

            return;
        }

        writer->writeFromAudioSampleBuffer (captured, 0, captured.getNumSamples());
    }

    auto* slot = getSlot (*track, rec.scene);

    if (importAudio (*track, rec.scene, file))
        if (slot != nullptr)
            if (auto* clip = slot->getClip())
            {
                clip->setName ("Loop " + juce::String (rec.scene + 1));

                if (auto lh = clip->getLaunchHandle())
                    lh->play (getLaunchPosition (session.getEdit()));
            }

    session.markDirty();

    if (onChanged)
        onChanged();
}

void LoopController::timerCallback()
{
    if (! rec.active)
        return;

    if (! session.isPlaying())
    {
        cancelRecording();
        return;
    }

    if (rec.audio)
    {
        const double now = session.getPositionSeconds();
        const auto st = recorder->getState();

        if (st == AudioLoopRecorder::State::done)
        {
            finishAudioRecording();
        }
        else if (st == AudioLoopRecorder::State::waiting && now > rec.startSeconds + 0.5)
        {
            cancelRecording();

            if (session.onMessage)
                session.onMessage (u8"No llegó señal de la interfaz de audio; la grabación se canceló."_s);
        }
        else if (st == AudioLoopRecorder::State::idle || st == AudioLoopRecorder::State::failed)
        {
            cancelRecording();
        }

        return;
    }

    // se cierra un poquito antes del final para que el clip esté listo y arranque justo en el compás siguiente
    if (session.getPositionSeconds() >= rec.endSeconds - 0.07)
        finishRecording();
}

void LoopController::finishRecording()
{
    rec.active = false;
    session.getCapture().stop();
    auto events = session.getCapture().takeEvents();

    auto* track = session.findTrack (rec.track);
    auto* slot = track != nullptr ? getSlot (*track, rec.scene) : nullptr;

    if (track == nullptr || slot == nullptr)
        return;

    auto notes = MidiCapture::buildNotes (events, rec.track, rec.startSeconds, rec.endSeconds);

    if (notes.empty())
    {
        if (session.onMessage)
            session.onMessage (u8"No se tocó nada, la celda quedó vacía."_s);

        if (onChanged)
            onChanged();

        return;
    }

    if (auto* old = slot->getClip())
        old->removeFromParent();

    const double bar = session.getBarSeconds();
    const double length = bar * rec.numBars;

    if (auto clip = te::insertMIDIClip (*slot, tracktion::TimeRange (session.toTime (0.0), session.toTime (length))))
    {
        MidiCapture::fillClip (*clip, notes, rec.startSeconds, session.getRecordQuantise());
        clip->setName ("Loop " + juce::String (rec.scene + 1));
        clip->setUsesProxy (false);
        clip->setLoopRangeBeats (clip->getEditBeatRange());

        // empieza justo en el compás siguiente
        if (auto lh = clip->getLaunchHandle())
            lh->play (getLaunchPosition (session.getEdit()));
    }

    session.markDirty();

    if (onChanged)
        onChanged();
}

//==============================================================================
void LoopController::clearCell (te::AudioTrack& t, int scene)
{
    if (auto* slot = getSlot (t, scene))
        if (auto* c = slot->getClip())
            c->removeFromParent();

    session.markDirty();

    if (onChanged)
        onChanged();
}

void LoopController::copyCell (te::AudioTrack& t, int from, int to)
{
    auto* src = getSlot (t, from);
    auto* dst = getSlot (t, to);

    if (src == nullptr || dst == nullptr || src == dst || src->getClip() == nullptr)
        return;

    if (auto* old = dst->getClip())
        old->removeFromParent();

    if (auto* mc = dynamic_cast<te::MidiClip*> (src->getClip()))
    {
        const auto len = mc->getPosition().getLength();

        if (auto copy = te::insertMIDIClip (*dst, tracktion::TimeRange (session.toTime (0.0), session.toTime (len.inSeconds()))))
        {
            for (auto* n : mc->getSequence().getNotes())
                copy->getSequence().addNote (n->getNoteNumber(), n->getStartBeat(), n->getLengthBeats(),
                                             n->getVelocity(), 0, &session.getEdit().getUndoManager());

            copy->setName (mc->getName());
            copy->setUsesProxy (false);
            copy->setLoopRangeBeats (copy->getEditBeatRange());
        }
    }
    else if (auto* wc = dynamic_cast<te::WaveAudioClip*> (src->getClip()))
    {
        importAudio (t, to, wc->getAudioFile().getFile());
    }

    session.markDirty();

    if (onChanged)
        onChanged();
}

bool LoopController::importAudio (te::AudioTrack& t, int scene, const juce::File& file, double lengthSeconds, double offsetSeconds)
{
    auto* slot = getSlot (t, scene);

    if (slot == nullptr || ! file.existsAsFile())
        return false;

    if (auto* old = slot->getClip())
        old->removeFromParent();

    te::AudioFile af (session.getEngine(), file);
    double secs = af.getLength();

    if (secs <= 0.0)
        return false;

    if (lengthSeconds > 0.0)
        secs = std::min (secs - offsetSeconds, lengthSeconds);

    auto wc = te::insertWaveClip (*slot, file.getFileNameWithoutExtension(), file,
                                  te::ClipPosition { { session.toTime (0.0), tracktion::TimeDuration::fromSeconds (secs) },
                                                     tracktion::TimeDuration::fromSeconds (offsetSeconds) },
                                  te::DeleteExistingClips::yes);

    if (wc == nullptr)
        return false;

    wc->setUsesProxy (false);
    wc->setLoopRangeBeats ({ tracktion::BeatPosition::fromBeats (0.0), wc->getLengthInBeats() });
    session.markDirty();

    if (onChanged)
        onChanged();

    return true;
}

te::MidiClip* LoopController::ensureMidiClip (te::AudioTrack& t, int scene, int numBars)
{
    auto* slot = getSlot (t, scene);

    if (slot == nullptr)
        return nullptr;

    if (auto* existing = dynamic_cast<te::MidiClip*> (slot->getClip()))
        return existing;

    if (slot->getClip() != nullptr)
        return nullptr;

    const double length = session.getBarSeconds() * numBars;

    if (auto clip = te::insertMIDIClip (*slot, tracktion::TimeRange (session.toTime (0.0), session.toTime (length))))
    {
        clip->setName ((session.getTrackInstrumentId (t).startsWith ("kit:") || session.getTrackInstrumentId (t) == "drums" || kindOf (t) == TrackKind::drums ? juce::String ("Ritmo ") : juce::String ("Loop ")) + juce::String (scene + 1));
        clip->setUsesProxy (false);
        clip->setLoopRangeBeats (clip->getEditBeatRange());
        session.markDirty();
        return clip.get();
    }

    return nullptr;
}

//==============================================================================
int LoopController::toSong (int repeats)
{
    repeats = juce::jmax (1, repeats);
    const double bar = session.getBarSeconds();
    auto* um = &session.getEdit().getUndoManager();
    int offsetBars = 0;

    for (int scene = 0; scene < numScenes; ++scene)
    {
        struct Item { te::AudioTrack* track; te::Clip* clip; int clipBars; };
        std::vector<Item> items;
        int sceneBars = 0;

        for (auto* t : session.getTracks())
            if (auto* slot = getSlot (*t, scene))
                if (auto* c = slot->getClip())
                {
                    const int b = juce::jmax (1, (int) std::ceil (c->getPosition().getLength().inSeconds() / bar - 1.0e-6));
                    items.push_back ({ t, c, b });
                    sceneBars = std::max (sceneBars, b);
                }

        if (items.empty())
            continue;

        for (int r = 0; r < repeats; ++r)
        {
            for (auto& it : items)
            {
                // un clip más corto que la escena se repite hasta llenarla
                for (int at = 0; at < sceneBars; at += it.clipBars)
                {
                    const double start = (offsetBars + r * sceneBars + at) * bar;
                    const double end = start + it.clipBars * bar;
                    const auto range = tracktion::TimeRange (session.toTime (start), session.toTime (end));

                    if (auto* mc = dynamic_cast<te::MidiClip*> (it.clip))
                    {
                        if (auto copy = te::insertMIDIClip (*it.track, mc->getName(), range))
                            for (auto* n : mc->getSequence().getNotes())
                                copy->getSequence().addNote (n->getNoteNumber(), n->getStartBeat(), n->getLengthBeats(),
                                                             n->getVelocity(), 0, um);
                    }
                    else if (auto* wc = dynamic_cast<te::WaveAudioClip*> (it.clip))
                    {
                        te::insertWaveClip (*it.track, wc->getName(), wc->getAudioFile().getFile(),
                                            te::ClipPosition { { range.getStart(), range.getLength() } },
                                            te::DeleteExistingClips::no);
                    }
                }
            }
        }

        offsetBars += repeats * sceneBars;
    }

    session.markDirty();

    if (onChanged)
        onChanged();

    return offsetBars;
}
} // namespace zapada
