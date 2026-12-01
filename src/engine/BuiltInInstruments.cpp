#include "BuiltInInstruments.h"
#include "engine/Text.h"
#include "GmCatalog.h"
#include "plugins/SfizzPlugin.h"
#include "plugins/CustomEffects.h"
#include "plugins/LimiterPlugin.h"
#include "plugins/Sf2Plugin.h"

namespace zapada
{
BuiltInInstruments::BuiltInInstruments (te::Engine& e)
    : engine (e)
{
    engine.getPluginManager().createBuiltInType<SfizzPlugin>();
    engine.getPluginManager().createBuiltInType<Sf2Plugin>();
    engine.getPluginManager().createBuiltInType<LimiterPlugin>();
    engine.getPluginManager().createBuiltInType<DistortionPlugin>();
    engine.getPluginManager().createBuiltInType<TremoloPlugin>();
    engine.getPluginManager().createBuiltInType<LoFiPlugin>();

    // Los de siempre, a un clic. Los ids quedan fijos porque se guardan en teclados.json.
    instruments = {
        { "piano",  "Piano",           "Favoritos", 0,   0 },
        { "epiano", u8"Piano eléctrico"_s, "Favoritos", 0,   4 },
        { "bass",   "Bajo",            "Favoritos", 0,   33 },
        { "synth",  "Sinte",           "Favoritos", 0,   81 },
        { "pad",    "Pad",             "Favoritos", 0,   89 },
        { "drums",  u8"Batería"_s,         "Favoritos", 128, 0 },
    };

    for (int p = 0; p < 128; ++p)
        instruments.push_back ({ "gm:" + juce::String (p), juce::String::fromUTF8 (gm::programs[p]),
                                 juce::String::fromUTF8 (gm::categories[p / 8]), 0, p });

    for (auto& kit : gm::drumKits)
        instruments.push_back ({ "kit:" + juce::String (kit.program), juce::String::fromUTF8 (kit.name),
                                 u8"Baterías"_s, 128, kit.program });

    numBuiltIn = instruments.size();
    rescanUserBanks();
}

static juce::File& libraryOverride() { static juce::File f; return f; }

void BuiltInInstruments::setLibraryFolderForTests (const juce::File& f)   { libraryOverride() = f; }

std::vector<Sf2PresetInfo> readSf2Presets (const juce::File& file)
{
    std::vector<Sf2PresetInfo> out;
    juce::FileInputStream in (file);

    if (! in.openedOk())
        return out;

    auto tag = [&in] (char (&t)[4]) { return in.read (t, 4) == 4; };
    char id[4], type[4];

    if (! tag (id) || std::memcmp (id, "RIFF", 4) != 0)
        return out;

    in.readInt();

    if (! tag (type) || std::memcmp (type, "sfbk", 4) != 0)
        return out;

    while (! in.isExhausted())
    {
        if (! tag (id))
            break;

        const auto size = (juce::int64) (juce::uint32) in.readInt();
        const auto bodyStart = in.getPosition();

        if (std::memcmp (id, "LIST", 4) == 0 && tag (type) && std::memcmp (type, "pdta", 4) == 0)
        {
            const auto end = bodyStart + size;

            while (in.getPosition() + 8 <= end)
            {
                char sid[4];

                if (! tag (sid))
                    break;

                const auto ssize = (juce::int64) (juce::uint32) in.readInt();
                const auto sstart = in.getPosition();

                if (std::memcmp (sid, "phdr", 4) == 0)
                {
                    const auto count = ssize / 38;

                    for (juce::int64 i = 0; i + 1 < count; ++i)      // el último es el marcador de fin (EOP)
                    {
                        char name[20] = {};
                        in.read (name, 20);
                        const int program = (juce::uint16) in.readShort();
                        const int bank = (juce::uint16) in.readShort();
                        in.setPosition (sstart + (i + 1) * 38);

                        juce::String n = juce::String::fromUTF8 (name, 20).trim();
                        out.push_back ({ n.isEmpty() ? "Preset" : n, bank, program });
                    }

                    return out;
                }

                in.setPosition (sstart + ssize + (ssize & 1));
            }

            return out;
        }

        in.setPosition (bodyStart + size + (size & 1));
    }

    return out;
}

void BuiltInInstruments::rescanUserBanks()
{
    instruments.resize (numBuiltIn);
    userBanks = 0;

    auto folder = getLibraryFolder();
    auto files = folder.findChildFiles (juce::File::findFiles, false, "*.sf2");
    files.sort();

    for (auto& f : files)
    {
        if (f.getFileName().equalsIgnoreCase ("GeneralUser-GS.sf2"))
            continue;

        auto presets = readSf2Presets (f);

        if (presets.empty())
            continue;

        ++userBanks;
        const auto category = u8"Banco: "_s + f.getFileNameWithoutExtension();

        for (auto& p : presets)
            instruments.push_back ({ "sf2:" + f.getFileName() + ":" + juce::String (p.bank) + ":" + juce::String (p.program),
                                     p.bank == 128 ? p.name + u8" (batería)"_s : p.name, category,
                                     p.bank, p.program, {}, f.getFullPathName() });
    }
}

const InstrumentInfo* BuiltInInstruments::find (const juce::String& id) const
{
    for (auto& i : instruments)
        if (i.id == id)
            return &i;

    return nullptr;
}

std::vector<juce::String> BuiltInInstruments::getCategories() const
{
    std::vector<juce::String> out;

    for (auto& i : instruments)
        if (std::find (out.begin(), out.end(), i.category) == out.end())
            out.push_back (i.category);

    return out;
}

juce::File BuiltInInstruments::getLibraryFolder()
{
    if (libraryOverride() != juce::File())
        return libraryOverride();

    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
               .getChildFile ("Zapada").getChildFile ("library");
}

juce::File BuiltInInstruments::findSoundFont()
{
    const juce::String name = "GeneralUser-GS.sf2";

    const auto app = juce::File::getSpecialLocation (juce::File::currentApplicationFile);
    const juce::File candidates[] =
    {
        getLibraryFolder().getChildFile (name),
        app.getChildFile ("Contents/Resources").getChildFile (name),           // macOS (.app)
        app.getParentDirectory().getChildFile ("resources").getChildFile (name), // Windows / Linux
        app.getParentDirectory().getChildFile (name),
    };

    for (auto& f : candidates)
        if (f.existsAsFile())
            return f;

   #ifdef ZAPADA_SF2_PATH
    // al desarrollar y en los tests, el banco queda en la carpeta de compilación
    if (juce::File (ZAPADA_SF2_PATH).existsAsFile())
        return juce::File (ZAPADA_SF2_PATH);
   #endif

    return {};
}

Sf2Plugin* BuiltInInstruments::findSf2 (te::AudioTrack& track)
{
    for (auto* p : track.pluginList)
        if (auto* sf2 = dynamic_cast<Sf2Plugin*> (p))
            return sf2;

    return nullptr;
}

bool BuiltInInstruments::loadInto (te::AudioTrack& track, const juce::String& instrumentId)
{
    const auto* info = find (instrumentId);

    if (info == nullptr)
        info = find ("piano");

    // camino rápido: ya hay un plugin SF2 en la pista, solo se le cambia el programa
    const auto bankFile = info->sf2File.isNotEmpty() ? juce::File (info->sf2File) : findSoundFont();

    if (info->sfzFile.isEmpty())
        if (auto* existing = findSf2 (track))
            if (bankFile.existsAsFile())
                if (existing->setSound (bankFile, info->gmBank, info->gmProgram))
                    return true;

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

    if (bankFile.existsAsFile())
    {
        if (auto plugin = cache.createNewPlugin (Sf2Plugin::xmlTypeName, {}))
        {
            track.pluginList.insertPlugin (plugin, 0, nullptr);

            if (auto* p = dynamic_cast<Sf2Plugin*> (plugin.get()))
                if (p->setSound (bankFile, info->gmBank, info->gmProgram))
                    return true;

            plugin->deleteFromParent();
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
