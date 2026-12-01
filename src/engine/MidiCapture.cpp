#include "MidiCapture.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace zapada
{
void MidiCapture::start()
{
    const juce::ScopedLock sl (lock);
    events.clear();
    capturing = true;
}

void MidiCapture::add (te::EditItemID track, const juce::MidiMessage& m, double editSeconds)
{
    if (! capturing.load() || std::isnan (editSeconds))
        return;

    const juce::ScopedLock sl (lock);
    events.push_back ({ track, m, editSeconds });
}

std::vector<MidiCapture::Event> MidiCapture::takeEvents()
{
    const juce::ScopedLock sl (lock);
    auto out = std::move (events);
    events.clear();
    return out;
}

std::vector<MidiCapture::Note> MidiCapture::buildNotes (const std::vector<Event>& all, te::EditItemID track,
                                                        double from, double to)
{
    std::vector<Event> mine;

    for (auto& e : all)
        if (e.track == track)
            mine.push_back (e);

    std::stable_sort (mine.begin(), mine.end(), [] (const Event& a, const Event& b) { return a.editSeconds < b.editSeconds; });

    struct Pending { double start; int velocity; };
    std::map<int, Pending> down;                // nota -> cuándo empezó
    std::vector<Note> notes;
    std::vector<size_t> sustained;              // índices de notas soltadas con el pedal abajo
    bool pedal = false;

    auto closeNote = [&] (int pitch, double end)
    {
        auto it = down.find (pitch);

        if (it == down.end())
            return;

        notes.push_back ({ pitch, it->second.velocity, it->second.start, end });

        if (pedal)
            sustained.push_back (notes.size() - 1);

        down.erase (it);
    };

    for (auto& e : mine)
    {
        const auto& m = e.message;

        if (m.isNoteOn())
        {
            // una nota nueva sobre la misma nota que sigue sonando: se corta la anterior
            if (down.count (m.getNoteNumber()) != 0)
                closeNote (m.getNoteNumber(), e.editSeconds);

            if (e.editSeconds >= from && e.editSeconds < to)
                down[m.getNoteNumber()] = { e.editSeconds, (int) m.getVelocity() };
        }
        else if (m.isNoteOff())
        {
            closeNote (m.getNoteNumber(), e.editSeconds);
        }
        else if (m.isController() && m.getControllerNumber() == 64)
        {
            const bool nowDown = m.getControllerValue() >= 64;

            if (pedal && ! nowDown)
                for (auto idx : sustained)
                    notes[idx].endSeconds = std::max (notes[idx].endSeconds, e.editSeconds);

            if (pedal && ! nowDown)
                sustained.clear();

            pedal = nowDown;
        }
    }

    // lo que sigue sonando al final se corta en el borde de la ventana
    for (auto& [pitch, p] : down)
        notes.push_back ({ pitch, p.velocity, p.start, to });

    for (auto idx : sustained)
        notes[idx].endSeconds = to;

    for (auto& n : notes)
        n.endSeconds = std::min (std::max (n.endSeconds, n.startSeconds + 0.02), to);

    std::sort (notes.begin(), notes.end(), [] (const Note& a, const Note& b) { return a.startSeconds < b.startSeconds; });
    return notes;
}

void MidiCapture::fillClip (te::MidiClip& clip, const std::vector<Note>& notes, double clipStartSeconds, double quantiseBeats)
{
    auto& tempo = clip.edit.tempoSequence;
    const double clipStartBeats = tempo.toBeats (tracktion::TimePosition::fromSeconds (clipStartSeconds)).inBeats();
    auto* um = &clip.edit.getUndoManager();

    for (auto& n : notes)
    {
        double start = tempo.toBeats (tracktion::TimePosition::fromSeconds (n.startSeconds)).inBeats() - clipStartBeats;
        double end   = tempo.toBeats (tracktion::TimePosition::fromSeconds (n.endSeconds)).inBeats() - clipStartBeats;

        if (quantiseBeats > 0.0)
        {
            const double length = end - start;
            start = std::round (start / quantiseBeats) * quantiseBeats;
            end = start + std::max (length, quantiseBeats * 0.5);
        }

        start = std::max (0.0, start);
        end = std::max (end, start + 0.05);

        clip.getSequence().addNote (juce::jlimit (0, 127, n.pitch),
                                    tracktion::BeatPosition::fromBeats (start),
                                    tracktion::BeatDuration::fromBeats (end - start),
                                    juce::jlimit (1, 127, n.velocity), 0, um);
    }
}
} // namespace zapada
