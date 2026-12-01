#include "Effects.h"
#include "plugins/CustomEffects.h"
#include "engine/Text.h"

namespace zapada
{
const std::vector<EffectInfo>& getEffectCatalog()
{
    static const std::vector<EffectInfo> list =
    {
        { "reverb",     "Reverb",             "Espacio: de un cuarto a una catedral",   te::ReverbPlugin::xmlTypeName },
        { "delay",      "Eco",                "Repeticiones del sonido",                te::DelayPlugin::xmlTypeName },
        { "chorus",     "Chorus",             u8"Sonido más ancho y brillante"_s,           te::ChorusPlugin::xmlTypeName },
        { "compressor", "Compresor",          u8"Parejo el volumen, más cuerpo"_s,          te::CompressorPlugin::xmlTypeName },
        { "eq",         "Ecualizador",        "Graves, medios y agudos",                te::EqualiserPlugin::xmlTypeName },
        { "phaser",     "Phaser",             u8"Barrido psicodélico"_s,                    te::PhaserPlugin::xmlTypeName },
        { "lowpass",    "Filtro pasa-bajos",  "Oscurece el sonido",                     te::LowPassPlugin::xmlTypeName },
        { "distortion", u8"Distorsión"_s,    u8"De un calorcito a un fuzz"_s,           DistortionPlugin::xmlTypeName },
        { "tremolo",    u8"Trémolo"_s,       u8"El volumen sube y baja al ritmo"_s,    TremoloPlugin::xmlTypeName },
        { "lofi",       "Lo-fi",              u8"Sonido sucio de radio o consola vieja"_s, LoFiPlugin::xmlTypeName },
        { "pitch",      "Cambio de tono",     u8"Sube o baja la afinación"_s,               te::PitchShiftPlugin::xmlTypeName },
    };

    return list;
}

const EffectInfo* findEffect (const juce::String& id)
{
    for (auto& e : getEffectCatalog())
        if (e.id == id)
            return &e;

    return nullptr;
}

const EffectInfo* effectInfoFor (te::Plugin& p)
{
    const auto type = p.getPluginType();

    for (auto& e : getEffectCatalog())
        if (type == e.xmlType)
            return &e;

    return nullptr;
}

std::vector<te::Plugin*> getInserts (te::PluginList& list)
{
    std::vector<te::Plugin*> out;

    for (auto* p : list)
        if (effectInfoFor (*p) != nullptr)
            out.push_back (p);

    return out;
}

std::vector<te::Plugin*> getInserts (te::AudioTrack& track)
{
    return getInserts (track.pluginList);
}
} // namespace zapada
