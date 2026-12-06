#pragma once

#include "TrackKinds.h"
#include <functional>
#include <memory>

namespace zapada
{
/** Le dice a Tracktion cómo correr las tareas largas (exportar) y cómo avisar errores. */
class ZapadaUIBehaviour : public te::UIBehaviour
{
public:
    std::function<void (const juce::String&)> onWarning;

    void runTaskWithProgressBar (te::ThreadPoolJobWithProgress& job) override
    {
        // exportar es más rápido que tocar: se corre completo, sin ventanita
        while (job.runJob() == juce::ThreadPoolJob::jobNeedsRunningAgain)
            juce::Thread::yield();
    }

    void showWarningMessage (const juce::String& m) override
    {
        DBG ("Tracktion: " << m);

        if (onWarning)
            onWarning (m);
    }

    void showInfoMessage (const juce::String&) override {}
};

/** Límites más generosos que los de fábrica: la cadena de efectos es libre. */
class ZapadaBehaviour : public te::EngineBehaviour
{
public:
    te::EditLimits getEditLimits() override
    {
        te::EditLimits limits;
        limits.maxPluginsOnTrack = 64;
        limits.maxNumMasterPlugins = 40;
        return limits;
    }
};

/** Deja en silencio lo que sale por la placa de sonido (todo lo demás se procesa igual).
    Lo usan los tests y las capturas: la PC no tiene que sonar mientras se prueba. */
class SilentOutputProcessor : public juce::AudioProcessor
{
public:
    const juce::String getName() const override                         { return "Silencio"; }
    void prepareToPlay (double, int) override                           {}
    void releaseResources() override                                    {}
    void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&) override  { b.clear(); }
    double getTailLengthSeconds() const override                        { return 0.0; }
    bool acceptsMidi() const override                                   { return false; }
    bool producesMidi() const override                                  { return false; }
    juce::AudioProcessorEditor* createEditor() override                 { return nullptr; }
    bool hasEditor() const override                                     { return false; }
    int getNumPrograms() override                                       { return 1; }
    int getCurrentProgram() override                                    { return 0; }
    void setCurrentProgram (int) override                               {}
    const juce::String getProgramName (int) override                    { return {}; }
    void changeProgramName (int, const juce::String&) override          {}
    void getStateInformation (juce::MemoryBlock&) override              {}
    void setStateInformation (const void*, int) override                {}
};

/** Tests y capturas: los motores que se creen después no suenan por los parlantes. */
inline bool& silentOutputForTests()     { static bool silent = false; return silent; }

inline std::unique_ptr<te::Engine> createEngine (ZapadaUIBehaviour** uiOut = nullptr)
{
    auto ui = std::make_unique<ZapadaUIBehaviour>();

    if (uiOut != nullptr)
        *uiOut = ui.get();

    auto engine = std::make_unique<te::Engine> ("Zapada", std::move (ui), std::make_unique<ZapadaBehaviour>());

    if (silentOutputForTests())
        engine->getDeviceManager().setGlobalOutputAudioProcessor (std::make_unique<SilentOutputProcessor>());

    return engine;
}
} // namespace zapada
