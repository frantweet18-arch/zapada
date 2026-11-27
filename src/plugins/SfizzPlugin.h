#pragma once

#include <tracktion_engine/tracktion_engine.h>
#include <memory>

namespace sfz { class Sfizz; }

namespace zapada
{
namespace te = tracktion::engine;

/** Instrumento interno que toca archivos SFZ con sfizz. */
class SfizzPlugin : public te::Plugin
{
public:
    static const char* getPluginName()  { return "Sfizz"; }
    static const char* xmlTypeName;

    explicit SfizzPlugin (te::PluginCreationInfo);
    ~SfizzPlugin() override;

    /** Carga un .sfz. Devuelve false si no se pudo. Llamar desde el hilo de mensajes. */
    bool loadSfz (const juce::File&);
    juce::File getSfzFile() const;
    bool hasInstrument() const noexcept         { return loaded.load(); }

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
    std::unique_ptr<sfz::Sfizz> synth;
    juce::CriticalSection lock;
    std::atomic<bool> loaded { false };
    juce::CachedValue<juce::String> sfzPath;
    double sampleRate = 48000.0;
    int blockSize = 512;
    juce::HeapBlock<float> scratchL, scratchR;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SfizzPlugin)
};
} // namespace zapada
