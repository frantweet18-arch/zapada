#pragma once

#include <tracktion_engine/tracktion_engine.h>

namespace zapada
{
namespace te = tracktion::engine;

/** Texto con los dispositivos de audio y MIDI que ve la app (útil para la pantalla
    de "Estado" y para pedir ayuda si algo no suena). */
juce::String describeDevices (te::Engine&);
} // namespace zapada
