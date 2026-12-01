#pragma once

#include "Text.h"
#include <tracktion_engine/tracktion_engine.h>

namespace zapada
{
namespace te = tracktion::engine;

/** Etiquetas que Zapada le pone a sus pistas (se guardan dentro del proyecto). */
namespace tags
{
    inline const juce::Identifier keyboard ("zapadaKeyboard");   // valor: id del teclado -> pista de teclas
    inline const juce::Identifier drums    ("zapadaDrums");      // valor: id del teclado -> pista de pads
    inline const juce::Identifier kind     ("zapadaKind");       // "audio" | "instrument"
    inline const juce::Identifier input    ("zapadaInput");      // pistas de audio: 0 = micrófono, 1 = guitarra
    inline const juce::Identifier instrument ("zapadaInstrument"); // pistas de instrumento: id del instrumento
    inline const juce::Identifier colour   ("zapadaColour");
}

enum class TrackKind { keyboard, drums, audio, instrument, other };

inline TrackKind kindOf (const te::Track& t)
{
    if (t.state.hasProperty (tags::keyboard))   return TrackKind::keyboard;
    if (t.state.hasProperty (tags::drums))      return TrackKind::drums;

    const auto k = t.state[tags::kind].toString();

    if (k == "audio")                           return TrackKind::audio;
    if (k == "instrument")                      return TrackKind::instrument;

    return TrackKind::other;
}

inline bool isMidiTrack (const te::Track& t)
{
    const auto k = kindOf (t);
    return k == TrackKind::keyboard || k == TrackKind::drums || k == TrackKind::instrument;
}

/** Paleta: cada pista (y cada teclado) tiene la suya. */
inline juce::Colour trackColour (int index)
{
    static const juce::uint32 palette[] = { 0xff4fc3f7, 0xffffb74d, 0xff81c784, 0xffba68c8,
                                            0xffe57373, 0xffffd54f, 0xff4db6ac, 0xfff06292 };
    return juce::Colour (palette[(size_t) juce::jmax (0, index) % 8]);
}
} // namespace zapada
