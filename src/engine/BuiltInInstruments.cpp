#include "BuiltInInstruments.h"
#include "engine/Text.h"
#include "GmCatalog.h"
#include "plugins/SfizzPlugin.h"
#include "plugins/CustomEffects.h"
#include "plugins/LimiterPlugin.h"
#include "plugins/Sf2Plugin.h"
#include "plugins/Dx7Plugin.h"

namespace zapada
{
namespace
{
const juce::String salamander = "pianos/salamander/salamander.sfz";
const juce::String upright    = "pianos/upright-kw/upright-kw.sfz";

InstrumentInfo sampled (juce::String id, juce::String label, juce::String category, juce::String sfz,
                        float bright, float gain, juce::String fallback)
{
    InstrumentInfo i;
    i.id = std::move (id);
    i.label = std::move (label);
    i.category = std::move (category);
    i.sfzFile = std::move (sfz);
    i.brightness = bright;
    i.gainDb = gain;
    i.fallback = std::move (fallback);
    return i;
}

InstrumentInfo gmSound (juce::String id, juce::String label, juce::String category, int bank, int program, float bright = 0.0f)
{
    InstrumentInfo i;
    i.id = std::move (id);
    i.label = std::move (label);
    i.category = std::move (category);
    i.gmBank = bank;
    i.gmProgram = program;
    i.brightness = bright;
    return i;
}

InstrumentInfo dx7 (juce::String id, juce::String label, juce::String category, juce::String voice, juce::String fallback)
{
    InstrumentInfo i;
    i.id = std::move (id);
    i.label = std::move (label);
    i.category = std::move (category);
    i.dx7Voice = std::move (voice);
    i.fallback = std::move (fallback);
    return i;
}
} // namespace

BuiltInInstruments::BuiltInInstruments (te::Engine& e)
    : engine (e)
{
    engine.getPluginManager().createBuiltInType<SfizzPlugin>();
    engine.getPluginManager().createBuiltInType<Sf2Plugin>();
    engine.getPluginManager().createBuiltInType<Dx7Plugin>();
    engine.getPluginManager().createBuiltInType<LimiterPlugin>();
    engine.getPluginManager().createBuiltInType<DistortionPlugin>();
    engine.getPluginManager().createBuiltInType<TremoloPlugin>();
    engine.getPluginManager().createBuiltInType<LoFiPlugin>();

    const juce::String fav = "Favoritos", pianos = "Pianos";

    // Los de siempre, a un clic. Los ids quedan fijos porque se guardan en teclados.json.
    instruments = {
        sampled ("piano",      "Piano de cola",                fav, salamander, 0.3f, 5.0f, "gm:0"),
        sampled ("piano-rock", "Piano brillante (rock)",       fav, salamander, 0.9f, 4.5f, "gm:1"),
        dx7     ("epiano",     u8"Piano eléctrico DX7"_s,      fav, "dx7:rom1a:10", "gm:4"),
        gmSound      ("bass",       "Bajo",                         fav, 0,   33),
        gmSound      ("synth",      "Sinte",                        fav, 0,   81),
        gmSound      ("pad",        "Pad",                          fav, 0,   89),
        gmSound      ("drums",      u8"Batería"_s,                  fav, 128, 0),

        // pianos de verdad (sampleados) y los clásicos de los 80
        sampled ("pno:c5",       "Piano de cola (Yamaha C5)",            pianos, salamander, 0.3f,  5.0f, "gm:0"),
        sampled ("pno:c5-rock",  "Piano de cola brillante (rock)",       pianos, salamander, 0.9f,  4.5f, "gm:1"),
        sampled ("pno:c5-soft",  "Piano de cola suave",                  pianos, salamander, 0.0f,  5.0f, "gm:0"),
        sampled ("pno:kw",       "Piano vertical (Kawai)",               pianos, upright,    0.15f, 3.0f, "gm:0"),
        sampled ("pno:kw-rock",  "Piano vertical brillante (rock)",      pianos, upright,    0.85f, 2.5f, "gm:1"),
        gmSound      ("pno:cp",       u8"Piano eléctrico de cola (tipo CP-70)"_s, pianos, 0, 2, 0.5f),
        dx7     ("pno:dx7-ep",   "DX7 E.PIANO 1",                        pianos, "dx7:rom1a:10", "gm:4"),
        dx7     ("pno:dx7-eg",   "DX7 E.GRAND 1 (tipo CP-80)",           pianos, "dx7:rom3b:1",  "gm:2"),
        dx7     ("pno:dx7-p1",   "DX7 PIANO 1",                          pianos, "dx7:rom1a:7",  "gm:1"),
        dx7     ("pno:dx7-p2",   "DX7 PIANO 2",                          pianos, "dx7:rom1a:8",  "gm:1"),
        dx7     ("pno:dx7-ht",   "DX7 HONKY TONK",                       pianos, "dx7:rom3b:3",  "gm:3"),
    };

    // los 256 sonidos de fábrica del DX7, por cartucho (ROM1A a ROM4B)
    for (auto& e : Dx7Library::get())
        instruments.push_back (dx7 (e.id, e.name, "DX7 " + e.cartridge.replace ("ROM", "ROM "), e.id, "gm:0"));

    // los pianos del banco GM llevan "(GM)" para no confundirse con los sampleados
    for (int p = 0; p < 128; ++p)
        instruments.push_back (gmSound ("gm:" + juce::String (p),
                                        juce::String::fromUTF8 (gm::programs[p]) + (p < 8 ? " (GM)" : ""),
                                        juce::String::fromUTF8 (gm::categories[p / 8]), 0, p));

    for (auto& kit : gm::drumKits)
        instruments.push_back (gmSound ("kit:" + juce::String (kit.program), juce::String::fromUTF8 (kit.name),
                                        u8"Baterías"_s, 128, kit.program));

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
        {
            auto info = gmSound ("sf2:" + f.getFileName() + ":" + juce::String (p.bank) + ":" + juce::String (p.program),
                            p.bank == 128 ? p.name + u8" (batería)"_s : p.name, category, p.bank, p.program);
            info.sf2File = f.getFullPathName();
            instruments.push_back (info);
        }
    }

    // archivos .sfz que agregue el usuario
    auto sfzFiles = folder.findChildFiles (juce::File::findFiles, true, "*.sfz");
    sfzFiles.sort();

    for (auto& f : sfzFiles)
        instruments.push_back (sampled ("sfz:" + f.getRelativePathFrom (folder).replaceCharacter ('\\', '/'),
                                        f.getFileNameWithoutExtension(), "Mis sonidos (SFZ)",
                                        f.getRelativePathFrom (folder).replaceCharacter ('\\', '/'), 0.0f, 0.0f, "gm:0"));
}

const InstrumentInfo* BuiltInInstruments::find (const juce::String& id) const
{
    for (auto& i : instruments)
        if (i.id == id)
            return &i;

    return nullptr;
}

bool BuiltInInstruments::isDrumKit (const juce::String& id) const
{
    if (auto* i = find (id))
        return i->dx7Voice.isEmpty() && i->sfzFile.isEmpty() && i->gmBank == 128;

    return id.startsWith ("kit:") || id == "drums";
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
        getBundledResourcesFolder().getChildFile (name),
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

juce::File BuiltInInstruments::resolveSfz (const juce::String& rel) const
{
    auto bundled = getBundledResourcesFolder().getChildFile (rel);

    if (bundled.existsAsFile())
        return bundled;

    return getLibraryFolder().getChildFile (rel);
}

bool BuiltInInstruments::isAvailable (const InstrumentInfo& info) const
{
    if (info.dx7Voice.isNotEmpty())
        return Dx7Library::find (info.dx7Voice) != nullptr;

    if (info.sfzFile.isNotEmpty())
        return resolveSfz (info.sfzFile).existsAsFile();

    return (info.sf2File.isNotEmpty() ? juce::File (info.sf2File) : findSoundFont()).existsAsFile();
}

LiveSynthPlugin* BuiltInInstruments::findSynth (te::AudioTrack& track)
{
    for (auto* p : track.pluginList)
        if (auto* s = dynamic_cast<LiveSynthPlugin*> (p))
            return s;

    return nullptr;
}

Sf2Plugin* BuiltInInstruments::findSf2 (te::AudioTrack& track)
{
    return dynamic_cast<Sf2Plugin*> (findSynth (track));
}

bool BuiltInInstruments::loadOnce (te::AudioTrack& track, const InstrumentInfo& info)
{
    if (! isAvailable (info))
        return false;

    const juce::String wantedType = info.dx7Voice.isNotEmpty() ? juce::String (Dx7Plugin::xmlTypeName)
                                  : info.sfzFile.isNotEmpty()  ? juce::String (SfizzPlugin::xmlTypeName)
                                                               : juce::String (Sf2Plugin::xmlTypeName);

    auto apply = [&] (LiveSynthPlugin& synth) -> bool
    {
        bool ok = false;

        if (auto* d = dynamic_cast<Dx7Plugin*> (&synth))
        {
            if (auto* entry = Dx7Library::find (info.dx7Voice))
            {
                d->setVoice (entry->voice);
                ok = true;
            }
        }
        else if (auto* s = dynamic_cast<SfizzPlugin*> (&synth))
        {
            s->setGainDb (info.gainDb);
            ok = s->loadSfz (resolveSfz (info.sfzFile));
        }
        else if (auto* f = dynamic_cast<Sf2Plugin*> (&synth))
        {
            const auto bank = info.sf2File.isNotEmpty() ? juce::File (info.sf2File) : findSoundFont();
            ok = f->setSound (bank, info.gmBank, info.gmProgram);
        }

        if (ok)
            synth.setBrightness (info.brightness);

        return ok;
    };

    // camino rápido: el mismo tipo de instrumento ya está en la pista, solo se le cambia el sonido
    if (auto* existing = findSynth (track))
        if (existing->getPluginType() == wantedType)
            if (apply (*existing))
                return true;

    // sacar el instrumento anterior
    for (int i = track.pluginList.size(); --i >= 0;)
        if (auto* p = track.pluginList[i])
            if (p->isSynth())
                p->deleteFromParent();

    if (auto plugin = track.edit.getPluginCache().createNewPlugin (wantedType, {}))
    {
        track.pluginList.insertPlugin (plugin, 0, nullptr);

        if (auto* synth = dynamic_cast<LiveSynthPlugin*> (plugin.get()))
        {
            if (apply (*synth))
            {
                track.edit.restartPlayback();
                return true;
            }
        }

        plugin->deleteFromParent();
    }

    return false;
}

bool BuiltInInstruments::loadInto (te::AudioTrack& track, const juce::String& instrumentId)
{
    const auto* info = find (instrumentId);

    if (info == nullptr)
        info = find ("piano");

    // si falta el sonido (por ejemplo, el paquete de pianos), se prueba el de respaldo
    for (int guard = 0; info != nullptr && guard < 4; ++guard)
    {
        if (loadOnce (track, *info))
            return true;

        info = info->fallback.isNotEmpty() ? find (info->fallback) : nullptr;
    }

    if (auto* gmPiano = find ("gm:0"))
        if (loadOnce (track, *gmPiano))
            return true;

    // sinte interno de respaldo (4OSC), para que siempre suene algo
    for (int i = track.pluginList.size(); --i >= 0;)
        if (auto* p = track.pluginList[i])
            if (p->isSynth())
                p->deleteFromParent();

    if (auto plugin = track.edit.getPluginCache().createNewPlugin (te::FourOscPlugin::xmlTypeName, {}))
    {
        track.pluginList.insertPlugin (plugin, 0, nullptr);
        track.edit.restartPlayback();
        return true;
    }

    return false;
}
} // namespace zapada
