#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace zapada
{
/** Emulación del Yamaha DX7 (el motor de Dexed / Music Synthesizer for Android, con el
    "Mark I", que imita el chip original). Polifónico, 16 voces, sin JUCE para que el motor
    quede aislado. Todo se usa desde el hilo de audio, salvo prepare() y setPatch(). */
class Dx7Engine
{
public:
    static constexpr int numVoices = 16;
    static constexpr int patchSize = 156;      // un sonido "desempacado" del DX7
    using Patch = std::array<uint8_t, patchSize>;

    Dx7Engine();
    ~Dx7Engine();

    void prepare (double sampleRate);
    void setPatch (const Patch&);

    void noteOn (int note, int velocity);
    void noteOff (int note);
    void controller (int number, int value);
    void pitchBend (int value14bit);
    void channelPressure (int value);
    void allNotesOff();
    void allSoundOff();

    /** Escribe (no suma) `count` muestras mono. */
    void render (float* out, int count);

    //==============================================================================
    /** Un cartucho de 32 sonidos (volcado SysEx de 4104 bytes, como los de la memoria del DX7). */
    struct Voice { std::string name; Patch patch {}; };
    static bool readCartridge (const uint8_t* data, size_t size, std::vector<Voice>& out);

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
} // namespace zapada
