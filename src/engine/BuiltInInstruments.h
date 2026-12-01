#pragma once

#include <tracktion_engine/tracktion_engine.h>

namespace zapada
{
namespace te = tracktion::engine;
class Sf2Plugin;

struct InstrumentInfo
{
    juce::String id;        // ej. "piano", "gm:40", "kit:8"
    juce::String label;     // lo que ve el usuario
    juce::String category;
    int gmBank = 0;         // 0 = melódicos, 128 = baterías (-1 = no usa el banco SF2)
    int gmProgram = 0;
    juce::String sfzFile;   // opcional: .sfz en la biblioteca que tiene prioridad sobre el banco SF2
    juce::String sf2File;   // opcional: ruta de otro banco .sf2 (bancos que agrega el usuario)
};

/** Un instrumento dentro de un archivo SoundFont. */
struct Sf2PresetInfo
{
    juce::String name;
    int bank = 0, program = 0;
};

/** Lee solo la lista de instrumentos de un .sf2 (rápido, sin cargar los samples). */
std::vector<Sf2PresetInfo> readSf2Presets (const juce::File&);

/** Lista de instrumentos disponibles y cómo cargarlos en una pista. */
class BuiltInInstruments
{
public:
    explicit BuiltInInstruments (te::Engine&);

    const std::vector<InstrumentInfo>& getAll() const noexcept   { return instruments; }
    const InstrumentInfo* find (const juce::String& id) const;

    /** Nombres de categorías en el orden en que se muestran. */
    std::vector<juce::String> getCategories() const;

    /** Carpeta donde viven los instrumentos extra (Application Support/Zapada/library). */
    static juce::File getLibraryFolder();
    static void setLibraryFolderForTests (const juce::File&);

    /** Vuelve a buscar bancos .sf2 en la carpeta de sonidos del usuario. */
    void rescanUserBanks();
    int getNumUserBanks() const noexcept    { return userBanks; }

    /** Banco SoundFont con los 128 instrumentos GM. Lo busca en la biblioteca del usuario,
        dentro de la app (Resources) y al lado del ejecutable. Puede no existir. */
    static juce::File findSoundFont();

    /** Pone el instrumento en la pista (reemplaza el que hubiera). Si no hay ni SFZ ni banco,
        cae al sinte interno para que siempre suene algo. */
    bool loadInto (te::AudioTrack&, const juce::String& instrumentId);

    /** El plugin SF2 de la pista, si tiene uno (se reutiliza al cambiar de instrumento,
        así el cambio es instantáneo y no corta lo que suena). */
    static Sf2Plugin* findSf2 (te::AudioTrack&);

private:
    te::Engine& engine;
    std::vector<InstrumentInfo> instruments;
    size_t numBuiltIn = 0;
    int userBanks = 0;
};
} // namespace zapada
