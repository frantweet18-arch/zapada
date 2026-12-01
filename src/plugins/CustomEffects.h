#pragma once

#include "engine/Text.h"
#include <tracktion_engine/tracktion_engine.h>

namespace zapada
{
namespace te = tracktion::engine;

/** Base común: efectos de Zapada con parámetros automatizables. */
class ZapadaEffect : public te::Plugin
{
public:
    explicit ZapadaEffect (te::PluginCreationInfo info) : te::Plugin (info) {}

    juce::String getSelectableDescription() override    { return getName(); }
    juce::String getShortName (int) override            { return getName().substring (0, 5); }
    int getNumOutputChannelsGivenInputs (int n) override { return juce::jmin (n, 2); }
    BusLayout getBusses() const override                { return BusLayout::singleStereoInOut(); }
    void deinitialise() override {}

protected:
    te::AutomatableParameter::Ptr makeParam (const juce::String& id, const juce::String& name, juce::NormalisableRange<float> range,
                                             juce::CachedValue<float>& cached, float defaultValue, const juce::String& suffix = {},
                                             int decimals = 2)
    {
        cached.referTo (state, id, getUndoManager(), defaultValue);

        auto p = addParam (id, name, range,
                           [suffix, decimals] (float v) { return juce::String (v, decimals) + suffix; },
                           [] (const juce::String& s) { return s.getFloatValue(); });
        p->attachToCurrentValue (cached);
        return p;
    }
};

/** Distorsión: satura la señal (de un calorcito a un fuzz), con control de tono y mezcla. */
class DistortionPlugin : public ZapadaEffect
{
public:
    static const char* getPluginName()  { return "Distorsion"; }
    static const char* xmlTypeName;

    explicit DistortionPlugin (te::PluginCreationInfo);
    ~DistortionPlugin() override;

    juce::String getName() const override               { return u8"Distorsión"_s; }
    juce::String getPluginType() override               { return xmlTypeName; }
    void initialise (const te::PluginInitialisationInfo&) override;
    void applyToBuffer (const te::PluginRenderContext&) override;

    juce::CachedValue<float> driveValue, toneValue, mixValue;
    te::AutomatableParameter::Ptr drive, tone, mix;

private:
    float lowState[2] = { 0.0f, 0.0f };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DistortionPlugin)
};

/** Trémolo: el volumen sube y baja al ritmo que elijas. */
class TremoloPlugin : public ZapadaEffect
{
public:
    static const char* getPluginName()  { return "Tremolo"; }
    static const char* xmlTypeName;

    explicit TremoloPlugin (te::PluginCreationInfo);
    ~TremoloPlugin() override;

    juce::String getName() const override               { return u8"Trémolo"_s; }
    juce::String getPluginType() override               { return xmlTypeName; }
    void initialise (const te::PluginInitialisationInfo&) override;
    void applyToBuffer (const te::PluginRenderContext&) override;

    juce::CachedValue<float> rateValue, depthValue;
    te::AutomatableParameter::Ptr rate, depth;

private:
    double sampleRate = 48000.0;
    double phase = 0.0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TremoloPlugin)
};

/** Lo-fi: baja los bits y la frecuencia de muestreo para un sonido sucio, de radio o consola vieja. */
class LoFiPlugin : public ZapadaEffect
{
public:
    static const char* getPluginName()  { return "LoFi"; }
    static const char* xmlTypeName;

    explicit LoFiPlugin (te::PluginCreationInfo);
    ~LoFiPlugin() override;

    juce::String getName() const override               { return "Lo-fi"; }
    juce::String getPluginType() override               { return xmlTypeName; }
    void initialise (const te::PluginInitialisationInfo&) override;
    void applyToBuffer (const te::PluginRenderContext&) override;

    juce::CachedValue<float> bitsValue, reductionValue, mixValue;
    te::AutomatableParameter::Ptr bits, reduction, mix;

private:
    float held[2] = { 0.0f, 0.0f };
    int counter = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LoFiPlugin)
};
} // namespace zapada
