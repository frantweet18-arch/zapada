#pragma once

#include "LiveSynthPlugin.h"
#include "Dx7Engine.h"

namespace zapada
{
/** El Yamaha DX7 dentro de Zapada. El sonido (156 bytes, el formato del DX7) se guarda
    con el proyecto, así que un proyecto abre igual aunque falten los cartuchos. */
class Dx7Plugin : public LiveSynthPlugin
{
public:
    static const char* getPluginName()  { return "DX7"; }
    static const char* xmlTypeName;

    explicit Dx7Plugin (te::PluginCreationInfo);
    ~Dx7Plugin() override;

    /** Cambia de sonido. Llamar desde el hilo de mensajes. */
    void setVoice (const Dx7Engine::Voice&);
    juce::String getVoiceName() const           { return voiceName.get(); }
    bool hasInstrument() const override         { return loaded.load(); }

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
    void applyStoredPatch();

    Dx7Engine engine;
    std::atomic<bool> loaded { false };
    juce::CachedValue<juce::String> patchData, voiceName;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Dx7Plugin)
};

/** Los cartuchos de fábrica del DX7 que vienen con la app (ROM1A a ROM4B, 256 sonidos). */
struct Dx7Library
{
    struct Entry { juce::String id, cartridge, name; Dx7Engine::Voice voice; };

    /** Lee los .syx de la carpeta dx7 (una sola vez). */
    static const std::vector<Entry>& get();
    static const Entry* find (const juce::String& id);
};
} // namespace zapada
