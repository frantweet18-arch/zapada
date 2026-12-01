#pragma once

#include "AudioLoopRecorder.h"
#include "Session.h"

namespace zapada
{
/** Modo Loop: una grilla de pistas por escenas. Cada celda es un clip que se repite en bucle
    y que se lanza siempre al comienzo del próximo compás. */
class LoopController : private juce::Timer
{
public:
    explicit LoopController (Session&);
    ~LoopController() override;

    struct CellInfo
    {
        te::Clip* clip = nullptr;
        bool playing = false;           // sonando ahora
        bool queued = false;            // va a empezar en el próximo compás
        bool stopQueued = false;        // va a parar en el próximo compás
        bool recording = false;         // grabando esta celda
        bool waitingToRecord = false;   // esperando el compás en que empieza a grabar
        double recordProgress = 0.0;    // 0..1 mientras graba
    };

    /** Compases de las celdas nuevas: 1, 2, 4 u 8. */
    int getBars() const noexcept            { return bars; }
    void setBars (int b)                    { bars = juce::jlimit (1, 8, b); }

    CellInfo getCell (te::AudioTrack&, int scene);

    /** Celda vacía: empieza a grabar en el próximo compás. Celda con clip: lo lanza o lo para. */
    void tapCell (te::AudioTrack&, int scene);
    void launchScene (int scene);
    void stopAll();

    void recordCell (te::AudioTrack&, int scene);
    void cancelRecording();
    bool isRecordingAny() const noexcept    { return rec.active; }
    AudioLoopRecorder& getAudioRecorder()   { return *recorder; }

    void clearCell (te::AudioTrack&, int scene);
    void copyCell (te::AudioTrack&, int fromScene, int toScene);
    bool importAudio (te::AudioTrack&, int scene, const juce::File&, double lengthSeconds = 0.0, double offsetSeconds = 0.0);

    /** El clip MIDI de la celda; lo crea vacío si no hay (para el secuenciador de pasos). */
    te::MidiClip* ensureMidiClip (te::AudioTrack&, int scene, int numBars);

    /** Copia las escenas a la línea de tiempo, una atrás de otra. Devuelve cuántos compases quedaron. */
    int toSong (int repeatsPerScene);

    /** Avisa a la interfaz cuando cambia algo (grabación terminada, celda borrada, etc.). */
    std::function<void()> onChanged;

private:
    void timerCallback() override;
    void finishRecording();
    void finishAudioRecording();
    te::ClipSlot* getSlot (te::AudioTrack&, int scene);
    void launchClip (te::Clip&);
    void stopClip (te::Clip&);

    Session& session;
    std::unique_ptr<AudioLoopRecorder> recorder;
    int bars = 2;

    struct Recording
    {
        bool active = false;
        te::EditItemID track;
        int scene = 0;
        double startSeconds = 0.0;
        double endSeconds = 0.0;
        int numBars = 2;
        bool audio = false;                 // grabando audio (por la entrada) en vez de MIDI
    } rec;
};
} // namespace zapada
