#include "BuiltInInstruments.h"
#include "plugins/SfizzPlugin.h"

namespace zapada
{
BuiltInInstruments::BuiltInInstruments (te::Engine& e)
    : engine (e)
{
    engine.getPluginManager().createBuiltInType<SfizzPlugin>();

    instruments = {
        { "piano",   "Piano",           "Teclas",  "piano/salamander.sfz" },
        { "epiano",  "Piano eléctrico", "Teclas",  "epiano/epiano.sfz" },
        { "bass",    "Bajo",            "Bajos",   "bass/growlybass.sfz" },
        { "synth",   "Sinte",           "Sintes",  {} },
        { "pad",     "Pad",             "Sintes",  {} },
        { "drums",   "Batería",         "Batería", "drums/kit.sfz" },
    };
}

const InstrumentInfo* BuiltInInstruments::find (const juce::String& id) const
{
    for (auto& i : instruments)
        if (i.id == id)
            return &i;

    return nullptr;
}

juce::File BuiltInInstruments::getLibraryFolder()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
               .getChildFile ("Zapada").getChildFile ("library");
}

bool BuiltInInstruments::loadInto (te::AudioTrack& track, const juce::String& instrumentId)
{
    const auto* info = find (instrumentId);

    if (info == nullptr)
        info = find ("piano");

    // sacar el instrumento anterior
    for (int i = track.pluginList.size(); --i >= 0;)
        if (auto* p = track.pluginList[i])
            if (p->isSynth())
                p->deleteFromParent();

    auto& cache = track.edit.getPluginCache();

    if (info->sfzFile.isNotEmpty())
    {
        auto sfz = getLibraryFolder().getChildFile (info->sfzFile);

        if (sfz.existsAsFile())
        {
            if (auto plugin = cache.createNewPlugin (SfizzPlugin::xmlTypeName, {}))
            {
                track.pluginList.insertPlugin (plugin, 0, nullptr);

                if (auto* sfizz = dynamic_cast<SfizzPlugin*> (plugin.get()))
                    if (sfizz->loadSfz (sfz))
                        return true;

                plugin->deleteFromParent();
            }
        }
    }

    // sinte interno de respaldo (4OSC)
    if (auto plugin = cache.createNewPlugin (te::FourOscPlugin::xmlTypeName, {}))
    {
        track.pluginList.insertPlugin (plugin, 0, nullptr);
        return true;
    }

    return false;
}
} // namespace zapada
