#pragma once

#include "LiveSynthPlugin.h"
#include <memory>

namespace sfz { class Sfizz; }

namespace zapada
{
/** Instrumento interno que toca archivos SFZ con sfizz (los pianos sampleados). */
class SfizzPlugin : public LiveSynthPlugin
{
public:
    static const char* getPluginName()  { return "Sfizz"; }
    static const char* xmlTypeName;

    explicit SfizzPlugin (te::PluginCreationInfo);
    ~SfizzPlugin() override;

    /** Carga un .sfz. Devuelve false si no se pudo. Llamar desde el hilo de mensajes.
        Si es el mismo que ya está cargado, no lo vuelve a leer. */
    bool loadSfz (const juce::File&);
    juce::File getSfzFile() const;
    bool hasInstrument() const override         { return loaded.load(); }

    /** Volumen propio del instrumento en dB (para emparejarlo con los demás). */
    void setGainDb (float db)                   { gainDb = db; }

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
    bool loadPath (const juce::File&);

    std::unique_ptr<sfz::Sfizz> synth;
    std::atomic<bool> loaded { false };
    juce::CachedValue<juce::String> sfzPath;
    juce::CachedValue<float> gainDb;
    juce::String loadedFile;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SfizzPlugin)
};
} // namespace zapada
