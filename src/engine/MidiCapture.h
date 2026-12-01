#pragma once

#include "TrackKinds.h"
#include <atomic>
#include <vector>

namespace zapada
{
/** Junta lo que se toca (con su posición exacta en el proyecto) para convertirlo en clips. */
class MidiCapture
{
public:
    struct Event
    {
        te::EditItemID track;
        juce::MidiMessage message;
        double editSeconds = 0.0;
    };

    struct Note
    {
        int pitch = 60;
        int velocity = 100;
        double startSeconds = 0.0;
        double endSeconds = 0.0;
    };

    void start();
    void stop()                            { capturing = false; }
    bool isCapturing() const noexcept      { return capturing.load(); }

    /** Desde el hilo MIDI. Ignora lo que no tiene posición (NaN). */
    void add (te::EditItemID track, const juce::MidiMessage&, double editSeconds);

    /** Saca todo lo juntado hasta ahora. */
    std::vector<Event> takeEvents();

    /** Arma las notas de una pista dentro de una ventana [from, to). El pedal de sustain
        alarga las notas que se sueltan con el pedal abajo. Las notas que siguen sonando
        al final se cortan en `to`. */
    static std::vector<Note> buildNotes (const std::vector<Event>&, te::EditItemID track, double from, double to);

    /** Vuelca notas (en segundos del proyecto) a un clip MIDI cuyo comienzo es `clipStart`.
        quantiseBeats > 0 alinea el comienzo de cada nota a esa grilla (ej. 0.25 = semicorcheas). */
    static void fillClip (te::MidiClip&, const std::vector<Note>&, double clipStartSeconds, double quantiseBeats);

private:
    juce::CriticalSection lock;
    std::vector<Event> events;
    std::atomic<bool> capturing { false };
};
} // namespace zapada
