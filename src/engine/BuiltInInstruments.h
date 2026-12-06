#pragma once

#include <tracktion_engine/tracktion_engine.h>

namespace zapada
{
namespace te = tracktion::engine;
class LiveSynthPlugin;
class Sf2Plugin;

struct InstrumentInfo
{
    juce::String id;        // ej. "piano", "gm:40", "kit:8", "dx7:rom1a:10"
    juce::String label;     // lo que ve el usuario
    juce::String category;
    int gmBank = 0;         // 0 = melódicos, 128 = baterías
    int gmProgram = 0;
    juce::String sfzFile;   // opcional: .sfz (ruta relativa a la carpeta de la app o a la biblioteca)
    juce::String sf2File;   // opcional: ruta de otro banco .sf2 (bancos que agrega el usuario)
    juce::String dx7Voice;  // opcional: sonido del DX7 ("dx7:rom1a:10")
    float brightness = 0.0f;
    float gainDb = 0.0f;
    juce::String fallback;  // si el sonido no está (falta el paquete), se usa este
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

    /** ¿Está el archivo de este instrumento? (los pianos y el DX7 vienen en paquetes aparte) */
    bool isAvailable (const InstrumentInfo&) const;

    /** Pone el instrumento en la pista (reemplaza el que hubiera). Si no se puede cargar,
        cae al de respaldo para que siempre suene algo. */
    bool loadInto (te::AudioTrack&, const juce::String& instrumentId);

    /** El instrumento interno de la pista (SF2, SFZ o DX7), si tiene uno. */
    static LiveSynthPlugin* findSynth (te::AudioTrack&);

    /** El plugin SF2 de la pista, si el instrumento es del banco GM. */
    static Sf2Plugin* findSf2 (te::AudioTrack&);

    /** ¿Es un kit de batería? (para el secuenciador de pasos y el piano roll) */
    bool isDrumKit (const juce::String& instrumentId) const;

private:
    juce::File resolveSfz (const juce::String&) const;
    bool loadOnce (te::AudioTrack&, const InstrumentInfo&);

    te::Engine& engine;
    std::vector<InstrumentInfo> instruments;
    size_t numBuiltIn = 0;
    int userBanks = 0;
};
} // namespace zapada
