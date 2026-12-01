#pragma once

#include <juce_core/juce_core.h>

/** Texto con tildes: u8"Batería"_s da un juce::String bien armado en cualquier plataforma. */
inline juce::String operator""_s (const char8_t* text, std::size_t length)
{
    return juce::String::fromUTF8 (reinterpret_cast<const char*> (text), (int) length);
}
