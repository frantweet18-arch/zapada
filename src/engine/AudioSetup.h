#pragma once

#include <tracktion_engine/tracktion_engine.h>

namespace zapada
{
namespace te = tracktion::engine;

enum class LatencyMode { low = 64, normal = 128, safe = 256 };

struct AudioSetup
{
    /** Devuelve el índice del dispositivo preferido (UMC22 / "USB Audio CODEC"), o -1. */
    static int findPreferredDevice (const juce::StringArray& names);

    /** Intenta dejar la UMC22 como entrada y salida a 48 kHz con el buffer pedido.
        Si no está, deja lo que haya. Devuelve una descripción para mostrar. */
    static juce::String apply (te::Engine&, LatencyMode = LatencyMode::normal);

    static juce::String describeCurrentDevice (te::Engine&);
};
} // namespace zapada
