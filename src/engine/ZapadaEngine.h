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

inline std::unique_ptr<te::Engine> createEngine (ZapadaUIBehaviour** uiOut = nullptr)
{
    auto ui = std::make_unique<ZapadaUIBehaviour>();

    if (uiOut != nullptr)
        *uiOut = ui.get();

    return std::make_unique<te::Engine> ("Zapada", std::move (ui), std::make_unique<ZapadaBehaviour>());
}
} // namespace zapada
