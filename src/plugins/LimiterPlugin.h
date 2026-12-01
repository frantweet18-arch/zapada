#pragma once

#include <tracktion_engine/tracktion_engine.h>

namespace zapada
{
namespace te = tracktion::engine;

/** Limitador suave para el master: no toca nada por debajo del umbral y por encima
    aplasta los picos suavemente, sin pasar nunca de 1.0 (nada satura). */
class LimiterPlugin : public te::Plugin
{
public:
    static const char* getPluginName()  { return "Limitador"; }
    static const char* xmlTypeName;

    explicit LimiterPlugin (te::PluginCreationInfo info) : te::Plugin (info) {}
    ~LimiterPlugin() override           { notifyListenersOfDeletion(); }

    /** La curva, aparte para poder probarla. */
    static float soft (float x, float threshold = 0.8f) noexcept
    {
        const float a = std::abs (x);

        if (a <= threshold)
            return x;

        const float range = 1.0f - threshold;
        const float y = threshold + range * std::tanh ((a - threshold) / range);
        return x < 0.0f ? -y : y;
    }

    juce::String getName() const override               { return getPluginName(); }
    juce::String getPluginType() override               { return xmlTypeName; }
    juce::String getSelectableDescription() override    { return getName(); }
    juce::String getShortName (int) override            { return "Lim"; }
    int getNumOutputChannelsGivenInputs (int n) override { return juce::jmin (n, 2); }
    BusLayout getBusses() const override                { return BusLayout::singleStereoInOut(); }
    void initialise (const te::PluginInitialisationInfo&) override {}
    void deinitialise() override {}

    /** Reloj del master: a qué hora real se procesó un bloque y a qué punto del proyecto correspondía.
        Con eso se alinea lo que entra por la interfaz de audio (grabación de loops). */
    bool getTimelineAtWall (double wallSeconds, double& editSeconds) const
    {
        if (! clockPlaying.load())
            return false;

        const double w = clockWall.load();

        if (juce::Time::getMillisecondCounterHiRes() * 0.001 - w > 0.5)
            return false;

        editSeconds = clockEdit.load() + (wallSeconds - w);
        return true;
    }

    void applyToBuffer (const te::PluginRenderContext& fc) override
    {
        clockPlaying = fc.isPlaying && ! fc.isRendering;

        if (clockPlaying.load())
        {
            clockWall = juce::Time::getMillisecondCounterHiRes() * 0.001;
            clockEdit = fc.editTime.getStart().inSeconds();
        }

        if (fc.destBuffer == nullptr)
            return;

        for (int ch = 0; ch < fc.destBuffer->getNumChannels(); ++ch)
        {
            auto* d = fc.destBuffer->getWritePointer (ch, fc.bufferStartSample);

            for (int i = 0; i < fc.bufferNumSamples; ++i)
                d[i] = soft (d[i]);
        }
    }

private:
    std::atomic<double> clockWall { 0.0 }, clockEdit { 0.0 };
    std::atomic<bool> clockPlaying { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LimiterPlugin)
};
} // namespace zapada
