#pragma once

#include "LiveSynthPlugin.h"

struct tsf;

namespace zapada
{
/** Instrumento interno que toca un banco SoundFont (.sf2) con TinySoundFont.
    Todas las instancias comparten los samples del banco (se cargan una sola vez). */
class Sf2Plugin : public LiveSynthPlugin
{
public:
    static const char* getPluginName()  { return "SF2"; }
    static const char* xmlTypeName;

    explicit Sf2Plugin (te::PluginCreationInfo);
    ~Sf2Plugin() override;

    /** Elige banco y programa (bank 0 = melódicos GM, bank 128 = baterías).
        Devuelve false si no se pudo cargar el archivo. Llamar desde el hilo de mensajes. */
    bool setSound (const juce::File& sf2, int bank, int program);
    bool hasInstrument() const override         { return loaded.load(); }
    int getProgram() const                      { return programNumber.get(); }
    int getBank() const                         { return bankNumber.get(); }
    juce::File getSoundFontFile() const         { return fromPortablePath (sf2Path.get()); }

    /** Cantidad de presets del banco cargado (para tests). */
    int getPresetCount() const;

    // te::Plugin
    juce::String getName() const override               { return getPluginName(); }
    juce::String getPluginType() override               { return xmlTypeName; }
    juce::String getSelectableDescription() override    { return getName(); }
    void restorePluginStateFromValueTree (const juce::ValueTree&) override;

protected:
    void prepareVoices (double sampleRate, int maxBlock) override;
    void handleMidi (const juce::MidiMessage&) override;
    void allSoundOff() override;
    void renderVoices (float* left, float* right, int count) override;

private:
    bool openAndApply();

    tsf* synth = nullptr;
    std::atomic<bool> loaded { false };
    juce::CachedValue<juce::String> sf2Path;
    juce::CachedValue<int> bankNumber, programNumber;
    juce::HeapBlock<float> interleaved;
    int interleavedSize = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Sf2Plugin)
};
} // namespace zapada
