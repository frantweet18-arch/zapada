#pragma once

#include <juce_core/juce_core.h>
#include <set>

namespace zapada
{
/** Un teclado MIDI que la app ya conoce, con el instrumento que se le asignó. */
struct KeyboardRecord
{
    juce::String id;            // id estable propio (no cambia aunque cambie el puerto USB)
    juce::String identifier;    // último identifier de CoreMIDI/WinMM visto
    juce::String name;          // nombre del dispositivo, ej. "MPK mini 3"
    juce::String instrumentId;  // id del instrumento elegido (teclas)
    juce::String drumKitId = "drums";   // batería que tocan los pads (canal 10)
    juce::StringArray favourites;       // 16 instrumentos para los pads en modo PROG CHANGE (PC 0-15)
    int colourIndex = 0;

    /** Los 16 favoritos de fábrica. */
    static juce::StringArray defaultFavourites();
};

/** Reconoce teclados ya vistos y guarda sus asignaciones en un JSON. */
class KeyboardRegistry
{
public:
    struct Resolution
    {
        KeyboardRecord* record = nullptr;
        bool isNew = false;
    };

    /** Busca el teclado: primero por identifier exacto, después por nombre (entre los
        que no están en uso ahora), y si no lo conoce crea uno nuevo.
        `inUse` son los ids de registros que ya están conectados. */
    Resolution resolve (const juce::String& identifier, const juce::String& name,
                        const std::set<juce::String>& inUse);

    KeyboardRecord* findById (const juce::String& id);
    void setInstrument (const juce::String& id, const juce::String& instrumentId);
    void setDrumKit (const juce::String& id, const juce::String& kitId);
    void setFavourite (const juce::String& id, int slot, const juce::String& instrumentId);

    bool loadFromFile (const juce::File&);
    bool saveToFile (const juce::File&) const;
    juce::String toJson() const;
    bool fromJson (const juce::String&);

    int size() const noexcept   { return (int) records.size(); }

private:
    std::vector<std::unique_ptr<KeyboardRecord>> records;
};
} // namespace zapada
