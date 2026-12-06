#pragma once

#include <tracktion_engine/tracktion_engine.h>

namespace zapada
{
namespace te = tracktion::engine;

/** Base de los instrumentos internos de Zapada (SF2, SFZ y DX7).

    Resuelve lo que tienen en común:
    - El MIDI que se toca en vivo entra directo desde el hilo MIDI (sin pasar por la interfaz)
      y suena al principio del próximo bloque de audio.
    - El reloj que traduce la hora real de un evento MIDI a posición del proyecto (para grabar).
    - El render en tramos: el audio se reparte entre los mensajes MIDI del bloque, y nunca se
      saltea un bloque por más grande que venga (antes un bloque mayor al esperado quedaba mudo).
    - El "brillo": un realce de agudos opcional para pianos con más presencia.

    Cada instrumento implementa handleMidi() y renderVoices(). */
class LiveSynthPlugin : public te::Plugin
{
public:
    explicit LiveSynthPlugin (te::PluginCreationInfo);
    ~LiveSynthPlugin() override;

    /** Mensaje MIDI en vivo, directo desde el hilo MIDI (o la interfaz, para escuchar una nota). */
    void pushLiveMidi (const juce::MidiMessage&);

    /** Convierte la hora real de un evento MIDI en posición del proyecto, usando la hora a la que
        el audio procesó el último bloque. false si no está sonando. */
    bool getTimelineTimeFor (double wallSeconds, double outputLatencySeconds, double& editSeconds) const;

    /** Para diagnóstico y tests: mensajes en vivo recibidos y bloques de audio procesados. */
    int getLiveMessagesReceived() const noexcept     { return liveReceived.load(); }
    int getLiveMessagesPlayed() const noexcept       { return livePlayed.load(); }
    int getBlocksRendered() const noexcept           { return blocksRendered.load(); }
    float getRecentPeak() const noexcept             { return recentPeak.load(); }

    /** ¿Tiene un sonido cargado y listo? */
    virtual bool hasInstrument() const = 0;

    /** Realce de agudos, 0 (apagado) a 1. Se guarda con el proyecto. */
    void setBrightness (float);
    float getBrightness() const                     { return brightness.get(); }

    // te::Plugin
    bool isSynth() override                             { return true; }
    bool takesMidiInput() override                      { return true; }
    bool producesAudioWhenNoAudioInput() override       { return true; }
    int getNumOutputChannelsGivenInputs (int) override  { return 2; }
    BusLayout getBusses() const override;
    void initialise (const te::PluginInitialisationInfo&) override;
    void deinitialise() override;
    void applyToBuffer (const te::PluginRenderContext&) override;

protected:
    /** Se llama con el lock tomado, en el hilo de audio. */
    virtual void prepareVoices (double sampleRate, int maxBlock) = 0;
    virtual void releaseVoices() {}
    virtual void handleMidi (const juce::MidiMessage&) = 0;
    virtual void allSoundOff() = 0;

    /** Escribe (no suma) `count` muestras estéreo en left/right. count <= maxBlock. */
    virtual void renderVoices (float* left, float* right, int count) = 0;

    /** Bloqueo entre el hilo de mensajes (cambio de sonido) y el de audio. */
    juce::CriticalSection lock;
    double sampleRate = 48000.0;
    int maxBlock = 512;

    juce::CachedValue<float> brightness;

private:
    void renderChunked (juce::AudioBuffer<float>& dest, int destStart, int count);
    void updateTone();

    juce::HeapBlock<float> scratchL, scratchR;
    juce::dsp::IIR::Filter<float> shelfL, shelfR, presenceL, presenceR;
    float toneFor = -1.0f;

    std::atomic<double> clockWall { 0.0 }, clockEdit { 0.0 };
    std::atomic<bool> clockPlaying { false };
    std::atomic<int> liveReceived { 0 }, livePlayed { 0 }, blocksRendered { 0 };
    std::atomic<float> recentPeak { 0.0f };

    struct RawMidi { juce::uint8 bytes[3] {}; juce::uint8 size = 0; };
    static constexpr int liveCapacity = 1024;
    juce::AbstractFifo liveFifo { liveCapacity };
    juce::SpinLock writeLock;
    RawMidi liveBuffer[liveCapacity];

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LiveSynthPlugin)
};

/** Rutas de archivos que se guardan en los proyectos: lo que viene con la app se guarda como
    "@app/..." para que el proyecto siga andando aunque la app se mueva de carpeta. */
juce::String toPortablePath (const juce::File&);
juce::File fromPortablePath (const juce::String&);

/** Carpeta de sonidos que vienen con la app (Contents/Resources en Mac, resources/ en Windows). */
juce::File getBundledResourcesFolder();
} // namespace zapada
