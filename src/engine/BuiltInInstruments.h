#pragma once

#include <tracktion_engine/tracktion_engine.h>

namespace zapada
{
namespace te = tracktion::engine;

struct InstrumentInfo
{
    juce::String id;        // ej. "piano"
    juce::String label;     // lo que ve el usuario
    juce::String category;
    juce::String sfzFile;   // relativo a la carpeta de la biblioteca; vacío = sinte interno
};

/** Lista de instrumentos disponibles y cómo cargarlos en una pista. */
class BuiltInInstruments
{
public:
    explicit BuiltInInstruments (te::Engine&);

    const std::vector<InstrumentInfo>& getAll() const noexcept   { return instruments; }
    const InstrumentInfo* find (const juce::String& id) const;

    /** Carpeta donde viven los instrumentos .sfz (Application Support/Zapada/library). */
    static juce::File getLibraryFolder();

    /** Pone el instrumento en la pista (reemplaza el que hubiera). Si el SFZ no está
        instalado, cae al sinte interno para que siempre suene algo. */
    bool loadInto (te::AudioTrack&, const juce::String& instrumentId);

private:
    te::Engine& engine;
    std::vector<InstrumentInfo> instruments;
};
} // namespace zapada
