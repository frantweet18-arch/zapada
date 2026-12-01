#include "CustomEffects.h"
#include <cmath>

namespace zapada
{
const char* DistortionPlugin::xmlTypeName = "zapadaDistortion";
const char* TremoloPlugin::xmlTypeName = "zapadaTremolo";
const char* LoFiPlugin::xmlTypeName = "zapadaLoFi";

//==============================================================================
DistortionPlugin::DistortionPlugin (te::PluginCreationInfo info) : ZapadaEffect (info)
{
    drive = makeParam ("drive", "Cantidad", { 0.0f, 1.0f }, driveValue, 0.35f);
    tone  = makeParam ("tone", "Tono", { 0.0f, 1.0f }, toneValue, 0.7f);
    mix   = makeParam ("mix", "Mezcla", { 0.0f, 1.0f }, mixValue, 1.0f);
}

DistortionPlugin::~DistortionPlugin()
{
    notifyListenersOfDeletion();
    drive->detachFromCurrentValue();
    tone->detachFromCurrentValue();
    mix->detachFromCurrentValue();
}

void DistortionPlugin::initialise (const te::PluginInitialisationInfo&)
{
    lowState[0] = lowState[1] = 0.0f;
}

void DistortionPlugin::applyToBuffer (const te::PluginRenderContext& fc)
{
    if (fc.destBuffer == nullptr)
        return;

    const float d = drive->getCurrentValue();
    const float gain = 1.0f + 40.0f * d * d;
    const float comp = 1.0f / std::sqrt (gain);
    const float t = tone->getCurrentValue();
    const float coeff = 0.03f + 0.9f * t * t;               // filtro de un polo para recortar los agudos
    const float m = mix->getCurrentValue();

    for (int ch = 0; ch < std::min (2, fc.destBuffer->getNumChannels()); ++ch)
    {
        auto* data = fc.destBuffer->getWritePointer (ch, fc.bufferStartSample);
        float& low = lowState[ch];

        for (int i = 0; i < fc.bufferNumSamples; ++i)
        {
            const float dry = data[i];
            const float wet = std::tanh (dry * gain) * comp;
            low += coeff * (wet - low);
            data[i] = dry + m * (low - dry);
        }
    }
}

//==============================================================================
TremoloPlugin::TremoloPlugin (te::PluginCreationInfo info) : ZapadaEffect (info)
{
    rate  = makeParam ("rate", "Velocidad", { 0.2f, 20.0f, 0.0f, 0.4f }, rateValue, 5.0f, " Hz", 1);
    depth = makeParam ("depth", "Profundidad", { 0.0f, 1.0f }, depthValue, 0.6f);
}

TremoloPlugin::~TremoloPlugin()
{
    notifyListenersOfDeletion();
    rate->detachFromCurrentValue();
    depth->detachFromCurrentValue();
}

void TremoloPlugin::initialise (const te::PluginInitialisationInfo& info)
{
    sampleRate = info.sampleRate;
    phase = 0.0;
}

void TremoloPlugin::applyToBuffer (const te::PluginRenderContext& fc)
{
    if (fc.destBuffer == nullptr)
        return;

    const double step = (double) rate->getCurrentValue() / sampleRate;
    const float dep = depth->getCurrentValue();
    const int channels = std::min (2, fc.destBuffer->getNumChannels());

    for (int i = 0; i < fc.bufferNumSamples; ++i)
    {
        const float lfo = 0.5f + 0.5f * (float) std::sin (phase * juce::MathConstants<double>::twoPi);
        const float g = 1.0f - dep * lfo;
        phase += step;

        if (phase >= 1.0)
            phase -= 1.0;

        for (int ch = 0; ch < channels; ++ch)
            fc.destBuffer->getWritePointer (ch, fc.bufferStartSample)[i] *= g;
    }
}

//==============================================================================
LoFiPlugin::LoFiPlugin (te::PluginCreationInfo info) : ZapadaEffect (info)
{
    bits      = makeParam ("bits", "Bits", { 3.0f, 16.0f }, bitsValue, 8.0f, {}, 1);
    reduction = makeParam ("reduction", u8"Reducción de muestreo"_s, { 1.0f, 40.0f }, reductionValue, 4.0f, "x", 1);
    mix       = makeParam ("mix", "Mezcla", { 0.0f, 1.0f }, mixValue, 1.0f);
}

LoFiPlugin::~LoFiPlugin()
{
    notifyListenersOfDeletion();
    bits->detachFromCurrentValue();
    reduction->detachFromCurrentValue();
    mix->detachFromCurrentValue();
}

void LoFiPlugin::initialise (const te::PluginInitialisationInfo&)
{
    held[0] = held[1] = 0.0f;
    counter = 0;
}

void LoFiPlugin::applyToBuffer (const te::PluginRenderContext& fc)
{
    if (fc.destBuffer == nullptr)
        return;

    const float levels = std::pow (2.0f, bits->getCurrentValue() - 1.0f);
    const int hold = std::max (1, juce::roundToInt (reduction->getCurrentValue()));
    const float m = mix->getCurrentValue();
    const int channels = std::min (2, fc.destBuffer->getNumChannels());

    for (int i = 0; i < fc.bufferNumSamples; ++i)
    {
        const bool resample = counter == 0;
        counter = (counter + 1) % hold;

        for (int ch = 0; ch < channels; ++ch)
        {
            auto* data = fc.destBuffer->getWritePointer (ch, fc.bufferStartSample);
            const float dry = data[i];

            if (resample)
                held[ch] = std::round (dry * levels) / levels;

            data[i] = dry + m * (held[ch] - dry);
        }
    }
}
} // namespace zapada
