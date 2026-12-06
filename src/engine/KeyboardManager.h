#pragma once

#include "BuiltInInstruments.h"
#include "KeyboardRegistry.h"
#include <functional>
#include <memory>

namespace zapada
{
class LiveSynthPlugin;

/** Lo último que mandó un teclado (para el monitor MIDI de Ajustes). */
struct MidiMonitorEvent
{
    enum class Route { none, keys, pads, knob, programChange, ignored };

    juce::uint8 bytes[3] {};
    int size = 0;
    Route route = Route::none;
    juce::uint32 timeMs = 0;

    juce::String describe() const;
};

/** Cómo está un teclado ahora: para encontrar por qué algo no suena. */
struct KeyboardStatus
{
    bool portOpen = false;
    int messages = 0;              // mensajes recibidos desde que se conectó
    juce::String keysSound;        // qué instrumento tienen las teclas
    bool keysReady = false;        // el instrumento de las teclas está cargado
    int keysReceived = 0, keysPlayed = 0, keysBlocks = 0;
    float keysPeak = 0.0f;
    float keysVolume = 0.8f;       // posición del fader de la pista de las teclas
    bool keysMuted = false;
    bool padsReady = false;
};

/** Un teclado conectado ahora mismo. */
struct ConnectedKeyboard
{
    juce::String recordId;
    juce::String identifier;
    juce::String name;
    te::EditItemID trackId;        // pista propia de las teclas
    te::EditItemID drumTrackId;    // pista de los pads (canal 10); inválida hasta que se usan
    te::EditItemID activeTrackId;  // pista donde suena y graba ahora (por defecto, la propia)
};

/** Central MIDI de Zapada.

    - Detecta teclados al enchufarlos o desenchufarlos y se acuerda de cada uno.
    - A cada teclado le arma una pista con su propio instrumento.
    - Las notas van directo al sonido desde el hilo MIDI (mínima latencia).
    - Lo que llega por el canal 10 (los pads del MPK) toca una batería en una pista aparte.
    - PROG CHANGE (0-15) elige uno de 16 instrumentos favoritos.
    - Las perillas K1-K8 (CC 70-77) se avisan a quien las quiera usar. */
class KeyboardManager : private juce::MidiInputCallback,
                        private juce::Timer
{
public:
    KeyboardManager (te::Engine&, BuiltInInstruments&, juce::File registryFile);
    ~KeyboardManager() override;

    /** Conecta con un proyecto (o con nada). Cierra y reabre los teclados. */
    void attachEdit (te::Edit*);

    /** Aparece un teclado que nunca se vio (hilo de mensajes). */
    std::function<void (const KeyboardRecord&)> onNewKeyboard;
    /** Cambió la lista de teclados o el instrumento de alguno (hilo de mensajes). */
    std::function<void()> onChanged;
    /** Se movió una perilla K1-K8: índice 0-7 y valor 0..1 (hilo de mensajes). */
    std::function<void (const juce::String& recordId, int knob, float value)> onKnob;
    /** Todo lo que se toca, para grabar: pista destino, mensaje y posición en el proyecto
        (en segundos; NaN si no está sonando el transporte). Se llama desde el hilo MIDI. */
    std::function<void (te::EditItemID track, const juce::MidiMessage&, double editSeconds)> onMidi;

    /** Latencia de salida del dispositivo de audio, en segundos (para alinear lo que se graba). */
    std::function<double()> getOutputLatency;

    const std::vector<ConnectedKeyboard>& getConnected() const noexcept   { return connected; }
    const KeyboardRecord* getRecord (const juce::String& recordId);
    KeyboardRecord* getMutableRecord (const juce::String& recordId);

    te::AudioTrack* getTrack (const ConnectedKeyboard&);
    te::AudioTrack* getDrumTrack (const ConnectedKeyboard&);
    te::AudioTrack* getActiveTrack (const ConnectedKeyboard&);

    /** Hace que el teclado toque y grabe en esta pista (null = vuelve a su pista propia). */
    void setActiveTrack (const juce::String& recordId, te::AudioTrack*);

    /** Avisa que una pista se va a borrar: ningún teclado la puede estar usando. */
    void releaseTrack (te::EditItemID);

    /** Qué teclado (si hay alguno) está tocando en esta pista. */
    const ConnectedKeyboard* findKeyboardFor (te::EditItemID track) const;

    void setInstrument (const juce::String& recordId, const juce::String& instrumentId);
    void setDrumKit (const juce::String& recordId, const juce::String& kitId);
    void setFavourite (const juce::String& recordId, int slot, const juce::String& instrumentId);
    void saveRegistry()   { registry.saveToFile (registryFile); }

    /** Qué tan fuerte se está tocando ahora (0..1, decae solo): para las luces de la interfaz. */
    float getActivity (const juce::String& recordId) const;

    /** Los últimos mensajes de un teclado (el más nuevo primero). */
    std::vector<MidiMonitorEvent> getRecentMessages (const juce::String& recordId, int max = 12) const;

    /** Estado de un teclado para el diagnóstico. */
    KeyboardStatus getStatus (const juce::String& recordId);

    /** El instrumento que suena con las teclas (o los pads) de un teclado. */
    LiveSynthPlugin* getKeysSynth (const juce::String& recordId);
    LiveSynthPlugin* getPadsSynth (const juce::String& recordId);

    /** Revisa los dispositivos MIDI ahora. */
    void sync();

    /** Reenvía un mensaje "como si viniera del teclado" (para probar sin hardware). */
    void simulateMessage (const juce::String& recordId, const juce::MidiMessage&);

    /** Conecta un teclado de mentira (sin puerto MIDI real) para probar el flujo completo.
        Devuelve el id del registro. */
    juce::String addVirtualKeyboard (const juce::String& name);

private:
    struct Connection;

    void timerCallback() override   { sync(); }
    void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage&) override;
    void route (Connection&, const juce::MidiMessage&);

    te::AudioTrack* findOrCreateTrack (const KeyboardRecord&, const juce::String& deviceName, bool drums);
    void ensureDrumTrack (Connection&);
    void applyInstrument (Connection&, bool drums);
    void closeAll();
    Connection* findConnection (const juce::String& recordId);

    te::Engine& engine;
    BuiltInInstruments& instruments;
    te::Edit* edit = nullptr;
    juce::File registryFile;
    KeyboardRegistry registry;
    std::vector<ConnectedKeyboard> connected;

    juce::CriticalSection connectionsLock;
    std::vector<std::unique_ptr<Connection>> connections;
    bool inSync = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KeyboardManager)
};
} // namespace zapada
