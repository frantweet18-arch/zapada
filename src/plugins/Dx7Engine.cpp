// Envoltorio del motor DX7 de Dexed (msfa). Sigue la lógica de voces de Dexed 0.9.4
// (PluginProcessor.cpp, GPLv3, Pascal Gauthier) en versión reducida.
#include "Dx7Engine.h"

// los de la biblioteca estándar van antes: el motor define macros cortas (N, min, max)
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <mutex>

#include "dexed/msfa/synth.h"
#include "dexed/msfa/dx7note.h"
#include "dexed/msfa/controllers.h"
#include "dexed/msfa/env.h"
#include "dexed/msfa/exp2.h"
#include "dexed/msfa/freqlut.h"
#include "dexed/msfa/lfo.h"
#include "dexed/msfa/pitchenv.h"
#include "dexed/msfa/sin.h"
#include "dexed/msfa/aligned_buf.h"
#include "dexed/EngineMkI.h"

namespace zapada
{
namespace
{
// Las tablas del motor son globales: se arman una vez por frecuencia de muestreo.
std::mutex tablesMutex;
double tablesRate = 0.0;
bool staticTables = false;

void ensureTables (double sampleRate)
{
    const std::lock_guard<std::mutex> g (tablesMutex);

    if (! staticTables)
    {
        Exp2::init();
        Tanh::init();
        Sin::init();
        staticTables = true;
    }

    if (std::abs (tablesRate - sampleRate) > 0.5)
    {
        Freqlut::init (sampleRate);
        Lfo::init (sampleRate);
        PitchEnv::init (sampleRate);
        Env::init_sr (sampleRate);
        tablesRate = sampleRate;
    }
}

EngineMkI& markI()
{
    static EngineMkI engine;
    return engine;
}
} // namespace

struct Dx7Engine::Impl
{
    struct VoiceState
    {
        Dx7Note note;
        int midiNote = -1;
        int velocity = 0;
        bool keydown = false;
        bool sustained = false;
        bool live = false;
    };

    VoiceState voices[numVoices];
    Controllers controllers;
    Lfo lfo;
    uint8_t data[patchSize] {};
    int currentNote = 0;
    bool sustain = false;

    float pending[N] {};
    int pendingPos = N;

    Impl()
    {
        controllers.values_[kControllerPitch] = 0x2000;
        controllers.values_[kControllerPitchRange] = 2;
        controllers.values_[kControllerPitchStep] = 0;
        controllers.masterTune = 0;
        controllers.modwheel_cc = 0;
        controllers.foot_cc = 0;
        controllers.breath_cc = 0;
        controllers.aftertouch_cc = 0;

        // la rueda de modulación hace vibrato (con el LFO del sonido), como en el DX7
        controllers.wheel.range = 99;
        controllers.wheel.pitch = true;
        controllers.wheel.amp = true;
        controllers.breath.range = 99;
        controllers.breath.amp = true;
        controllers.at.range = 50;
        controllers.at.pitch = true;
        controllers.core = &markI();
        controllers.refresh();
    }

    void keyup (int pitch)
    {
        pitch += data[144] - 24;

        for (auto& v : voices)
        {
            if (v.midiNote == pitch && v.keydown)
            {
                v.keydown = false;

                if (sustain)
                    v.sustained = true;
                else
                    v.note.keyup();

                return;
            }
        }
    }

    void keydown (int pitch, int velo)
    {
        if (velo == 0)
        {
            keyup (pitch);
            return;
        }

        pitch += data[144] - 24;

        // una voz libre; si no hay, la que lleva más tiempo sin tocarse (la próxima en la rueda)
        int note = currentNote;
        int chosen = -1;

        for (int i = 0; i < numVoices; ++i)
        {
            if (! voices[note].keydown)
            {
                chosen = note;
                break;
            }

            note = (note + 1) % numVoices;
        }

        if (chosen < 0)
            chosen = currentNote;

        currentNote = (chosen + 1) % numVoices;
        lfo.keydown();

        auto& v = voices[chosen];
        v.midiNote = pitch;
        v.velocity = velo;
        v.sustained = sustain;
        v.keydown = true;
        v.note.init (data, pitch, velo);

        if (data[136])
            v.note.oscSync();

        v.live = true;
    }

    void computeBlock()
    {
        AlignedBuf<int32_t, N> audiobuf;
        float sum[N] {};

        for (int j = 0; j < N; ++j)
            audiobuf.get()[j] = 0;

        const int32_t lfoValue = lfo.getsample();
        const int32_t lfoDelay = lfo.getdelay();

        for (auto& v : voices)
        {
            if (! v.live)
                continue;

            v.note.compute (audiobuf.get(), lfoValue, lfoDelay, &controllers);

            for (int j = 0; j < N; ++j)
            {
                int32_t val = audiobuf.get()[j] >> 4;
                const int clip = val < -(1 << 24) ? 0x8000 : val >= (1 << 24) ? 0x7fff : val >> 9;
                float f = (float) clip / (float) 0x8000;
                sum[j] += f > 1.0f ? 1.0f : f < -1.0f ? -1.0f : f;
                audiobuf.get()[j] = 0;
            }
        }

        std::memcpy (pending, sum, sizeof (pending));
        pendingPos = 0;
    }
};

Dx7Engine::Dx7Engine()
{
    ensureTables (48000.0);
    impl = std::make_unique<Impl>();
}

Dx7Engine::~Dx7Engine() = default;

void Dx7Engine::prepare (double sampleRate)
{
    ensureTables (sampleRate);
    allSoundOff();
    impl->lfo.reset (impl->data + 137);
}

void Dx7Engine::setPatch (const Patch& p)
{
    std::memcpy (impl->data, p.data(), patchSize);
    impl->lfo.reset (impl->data + 137);

    for (auto& v : impl->voices)
        if (v.live)
            v.note.update (impl->data, v.midiNote, v.velocity);
}

void Dx7Engine::noteOn (int note, int velocity)   { impl->keydown (note, velocity); }
void Dx7Engine::noteOff (int note)                { impl->keyup (note); }

void Dx7Engine::controller (int number, int value)
{
    auto& c = impl->controllers;

    switch (number)
    {
        case 1:   c.modwheel_cc = value; c.refresh(); break;
        case 2:   c.breath_cc = value;   c.refresh(); break;
        case 4:   c.foot_cc = value;     c.refresh(); break;

        case 64:
            impl->sustain = value > 63;

            if (! impl->sustain)
            {
                for (auto& v : impl->voices)
                {
                    if (v.sustained && ! v.keydown)
                    {
                        v.note.keyup();
                        v.sustained = false;
                    }
                }
            }
            break;

        case 120: allSoundOff(); break;
        case 123: allNotesOff(); break;
        default: break;
    }
}

void Dx7Engine::pitchBend (int value14bit)
{
    impl->controllers.values_[kControllerPitch] = value14bit;
}

void Dx7Engine::channelPressure (int value)
{
    impl->controllers.aftertouch_cc = value;
    impl->controllers.refresh();
}

void Dx7Engine::allNotesOff()
{
    impl->sustain = false;

    for (auto& v : impl->voices)
    {
        if (v.keydown || v.sustained)
        {
            v.keydown = false;
            v.sustained = false;
            v.note.keyup();
        }
    }
}

void Dx7Engine::allSoundOff()
{
    impl->sustain = false;

    for (auto& v : impl->voices)
    {
        v.midiNote = -1;
        v.keydown = false;
        v.sustained = false;
        v.live = false;
        v.note.oscSync();
    }

    std::memset (impl->pending, 0, sizeof (impl->pending));
    impl->pendingPos = N;
}

void Dx7Engine::render (float* out, int count)
{
    int i = 0;

    while (i < count)
    {
        if (impl->pendingPos >= N)
            impl->computeBlock();

        const int n = std::min (count - i, N - impl->pendingPos);
        std::memcpy (out + i, impl->pending + impl->pendingPos, sizeof (float) * (size_t) n);
        impl->pendingPos += n;
        i += n;
    }
}

//==============================================================================
bool Dx7Engine::readCartridge (const uint8_t* sysex, size_t size, std::vector<Voice>& out)
{
    // F0 43 0n 09 20 00 + 4096 bytes + checksum + F7
    if (size < 4104 || sysex[0] != 0xF0 || sysex[1] != 0x43 || sysex[3] != 0x09)
        return false;

    auto norm = [] (int v, int max) { return (uint8_t) (v <= max && v >= 0 ? v : (int) ((float) std::abs (v) / 255.0f * (float) max)); };

    out.clear();

    for (int idx = 0; idx < 32; ++idx)
    {
        const uint8_t* bulk = sysex + 6 + idx * 128;
        Voice voice;
        auto& p = voice.patch;

        for (int op = 0; op < 6; ++op)
        {
            for (int i = 0; i < 11; ++i)
                p[(size_t) (op * 21 + i)] = norm (bulk[op * 17 + i] & 0x7f, 99);

            const uint8_t curves = bulk[op * 17 + 11];
            p[(size_t) (op * 21 + 11)] = curves & 3;
            p[(size_t) (op * 21 + 12)] = (curves >> 2) & 3;
            const uint8_t detuneRs = bulk[op * 17 + 12];
            p[(size_t) (op * 21 + 13)] = detuneRs & 7;
            const uint8_t kvsAms = bulk[op * 17 + 13];
            p[(size_t) (op * 21 + 14)] = kvsAms & 3;
            p[(size_t) (op * 21 + 15)] = (kvsAms >> 2) & 7;
            p[(size_t) (op * 21 + 16)] = norm (bulk[op * 17 + 14] & 0x7f, 99);   // nivel de salida
            const uint8_t coarseMode = bulk[op * 17 + 15];
            p[(size_t) (op * 21 + 17)] = coarseMode & 1;
            p[(size_t) (op * 21 + 18)] = (coarseMode >> 1) & 31;
            p[(size_t) (op * 21 + 19)] = norm (bulk[op * 17 + 16] & 0x7f, 99);  // afinación fina
            p[(size_t) (op * 21 + 20)] = (detuneRs >> 3) & 15;
        }

        for (int i = 0; i < 8; ++i)
            p[(size_t) (126 + i)] = norm (bulk[102 + i] & 0x7f, 99);

        p[134] = norm (bulk[110] & 0x7f, 31);                // algoritmo
        const uint8_t oksFb = bulk[111];
        p[135] = oksFb & 7;                                  // feedback
        p[136] = (oksFb >> 3) & 1;                           // osc key sync

        for (int i = 0; i < 4; ++i)
            p[(size_t) (137 + i)] = norm (bulk[112 + i] & 0x7f, 99);   // LFO

        const uint8_t lfoBits = bulk[116];
        p[141] = lfoBits & 1;
        p[142] = (lfoBits >> 1) & 7;
        p[143] = (lfoBits >> 4) & 7;
        p[144] = norm (bulk[117] & 0x7f, 48);                // transposición

        char name[11] {};

        for (int i = 0; i < 10; ++i)
        {
            const char c = (char) (bulk[118 + i] & 0x7f);
            name[i] = c < 32 ? ' ' : c;
            p[(size_t) (145 + i)] = (uint8_t) name[i];
        }

        p[155] = 0x3f;   // los 6 operadores prendidos

        std::string n (name);

        while (! n.empty() && n.back() == ' ')
            n.pop_back();

        voice.name = n;
        out.push_back (voice);
    }

    return out.size() == 32;
}
} // namespace zapada
