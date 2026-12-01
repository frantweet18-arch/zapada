#pragma once

#include "TrackKinds.h"
#include <vector>

namespace zapada
{
/** Efectos que se pueden poner en una pista (hasta 4 por pista). */
struct EffectInfo
{
    juce::String id;
    juce::String label;
    juce::String help;
    const char* xmlType;
};

const std::vector<EffectInfo>& getEffectCatalog();
const EffectInfo* findEffect (const juce::String& id);

/** Efectos de una pista: lo que hay en su lista de plugins que no es el instrumento,
    el volumen, el medidor ni los envíos. */
std::vector<te::Plugin*> getInserts (te::AudioTrack&);
std::vector<te::Plugin*> getInserts (te::PluginList&);
const EffectInfo* effectInfoFor (te::Plugin&);

constexpr int maxInserts = 16;
constexpr int busReverb = 0;
constexpr int busDelay = 1;
} // namespace zapada
