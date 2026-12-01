#pragma once

#include <tracktion_engine/tracktion_engine.h>

struct tsf;

namespace zapada
{
namespace te = tracktion::engine;

/** Instrumento interno que toca un banco SoundFont (.sf2) con TinySoundFont.
    Todas las instancias comparten los samples del banco (se cargan una sola vez). */
class Sf2Plugin : public te::Plugin
{
public:
    static const char* getPluginName()  { return "SF2"; }
    static const char* xmlTypeName;

    explicit Sf2Plugin (te::PluginCreationInfo);
    ~Sf2Plugin() override;

    /** Elige banco y programa (bank 0 = melódicos GM, bank 128 = baterías).
        Devuelve false si no se pudo cargar el archivo. Llamar desde el hilo de mensajes. */
    bool setSound (const juce::File& sf2, int bank, int program);
    bool hasInstrument() const noexcept         { return loaded.load(); }
    int getProgram() const                      { return programNumber.get(); }
    int getBank() const                         { return bankNumber.get(); }

    /** Cantidad de presets del banco cargado (para tests). */
    int getPresetCount() const;

    /** Mensaje MIDI en vivo, directo desde el hilo MIDI (sin pasar por la interfaz).
        Seguro desde UN hilo productor; el audio lo consume al empezar el próximo bloque. */
    void pushLiveMidi (const juce::MidiMessage&);

    /** Convierte la hora real de un evento MIDI (la del hardware) en posición del proyecto,
        usando la hora a la que el audio procesó el último bloque. false si no está sonando. */
    bool getTimelineTimeFor (double wallSeconds, double outputLatencySeconds, double& editSeconds) const;

    // te::Plugin
    juce::String getName() const override               { return getPluginName(); }
    juce::String getPluginType() override               { return xmlTypeName; }
    juce::String getSelectableDescription() override    { return getName(); }
    bool isSynth() override                             { return true; }
    bool takesMidiInput() override                      { return true; }
    bool producesAudioWhenNoAudioInput() override       { return true; }
    int getNumOutputChannelsGivenInputs (int) override  { return 2; }
    BusLayout getBusses() const override;
    void initialise (const te::PluginInitialisationInfo&) override;
    void deinitialise() override;
    void applyToBuffer (const te::PluginRenderContext&) override;
    void restorePluginStateFromValueTree (const juce::ValueTree&) override;

private:
    bool openAndApply();
    void handleMessage (const juce::MidiMessage&);
    void renderSegment (juce::AudioBuffer<float>& dest, int destStart, int count);

    tsf* synth = nullptr;
    juce::CriticalSection lock;
    std::atomic<bool> loaded { false };
    juce::CachedValue<juce::String> sf2Path;
    juce::CachedValue<int> bankNumber, programNumber;
    double sampleRate = 48000.0;
    int blockSize = 512;
    juce::HeapBlock<float> scratch;

    std::atomic<double> clockWall { 0.0 }, clockEdit { 0.0 };
    std::atomic<bool> clockPlaying { false };

    struct RawMidi { juce::uint8 bytes[3] {}; juce::uint8 size = 0; };
    static constexpr int liveCapacity = 512;
    juce::AbstractFifo liveFifo { liveCapacity };
    RawMidi liveBuffer[liveCapacity];

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Sf2Plugin)
};
} // namespace zapada
