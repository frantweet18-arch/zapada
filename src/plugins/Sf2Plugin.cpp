#include "Sf2Plugin.h"

#define TSF_IMPLEMENTATION
#include "tsf/tsf.h"

#include <map>

namespace zapada
{
const char* Sf2Plugin::xmlTypeName = "zapadaSf2";

namespace
{
// Un solo "original" por archivo; cada plugin trabaja con una copia que comparte los samples.
// Solo se toca desde el hilo de mensajes.
tsf* getMasterFont (const juce::File& file)
{
    static std::map<juce::String, tsf*> masters;
    const auto key = file.getFullPathName();

    if (auto it = masters.find (key); it != masters.end() && it->second != nullptr)
        return it->second;

    tsf* font = nullptr;

    if (file.existsAsFile())
    {
        juce::MemoryBlock data;

        if (file.loadFileAsData (data))
            font = tsf_load_memory (data.getData(), (int) data.getSize());
    }

    // si no se pudo, no se recuerda el fallo: puede aparecer después (por ejemplo, al copiar la app)
    if (font != nullptr)
        masters[key] = font;

    return font;
}
} // namespace

Sf2Plugin::Sf2Plugin (te::PluginCreationInfo info)
    : LiveSynthPlugin (info)
{
    sf2Path.referTo (state, "sf2Path", getUndoManager());
    bankNumber.referTo (state, "bank", getUndoManager(), 0);
    programNumber.referTo (state, "program", getUndoManager(), 0);
}

Sf2Plugin::~Sf2Plugin()
{
    notifyListenersOfDeletion();

    const juce::ScopedLock sl (lock);
    loaded = false;

    if (synth != nullptr)
    {
        tsf_close (synth);
        synth = nullptr;
    }
}

int Sf2Plugin::getPresetCount() const
{
    return synth != nullptr ? tsf_get_presetcount (synth) : 0;
}

bool Sf2Plugin::openAndApply()
{
    const auto file = fromPortablePath (sf2Path.get());
    auto* master = getMasterFont (file);

    if (master == nullptr)
    {
        loaded = false;
        return false;
    }

    const juce::ScopedLock sl (lock);

    if (synth == nullptr)
    {
        synth = tsf_copy (master);

        if (synth == nullptr)
            return false;

        tsf_set_max_voices (synth, 64);
        tsf_set_output (synth, TSF_STEREO_INTERLEAVED, juce::roundToInt (sampleRate), -9.0f);
    }

    tsf_note_off_all (synth);

    int bank = bankNumber.get();
    int program = programNumber.get();

    // si la batería pedida no existe en el banco, probamos la estándar
    if (tsf_get_presetindex (synth, bank, program) < 0)
        program = 0;

    if (tsf_get_presetindex (synth, bank, program) < 0)
        bank = 0;

    loaded = tsf_channel_set_bank_preset (synth, 0, bank, program) != 0;
    return loaded.load();
}

bool Sf2Plugin::setSound (const juce::File& sf2, int bank, int program)
{
    sf2Path = toPortablePath (sf2);
    bankNumber = bank;
    programNumber = program;
    return openAndApply();
}

void Sf2Plugin::prepareVoices (double sr, int block)
{
    interleaved.calloc ((size_t) block * 2);
    interleavedSize = block;

    if (synth != nullptr)
        tsf_set_output (synth, TSF_STEREO_INTERLEAVED, juce::roundToInt (sr), -9.0f);

    if (synth == nullptr && sf2Path.get().isNotEmpty())
    {
        // se carga afuera del lock (openAndApply lo toma)
        const juce::ScopedUnlock su (lock);
        openAndApply();
    }
}

void Sf2Plugin::restorePluginStateFromValueTree (const juce::ValueTree& v)
{
    te::copyPropertiesToCachedValues (v, sf2Path, bankNumber, programNumber, brightness);

    if (sf2Path.get().isNotEmpty())
        openAndApply();
}

void Sf2Plugin::allSoundOff()
{
    if (synth != nullptr)
        tsf_channel_sounds_off_all (synth, 0);
}

void Sf2Plugin::handleMidi (const juce::MidiMessage& m)
{
    if (synth == nullptr)
        return;

    if (m.isNoteOn())                   tsf_channel_note_on (synth, 0, m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff())             tsf_channel_note_off (synth, 0, m.getNoteNumber());
    else if (m.isAllSoundOff())         tsf_channel_sounds_off_all (synth, 0);
    else if (m.isAllNotesOff())         tsf_channel_note_off_all (synth, 0);
    else if (m.isController())          tsf_channel_midi_control (synth, 0, m.getControllerNumber(), m.getControllerValue());
    else if (m.isPitchWheel())          tsf_channel_set_pitchwheel (synth, 0, m.getPitchWheelValue());
}

void Sf2Plugin::renderVoices (float* left, float* right, int count)
{
    if (synth == nullptr || count > interleavedSize)
    {
        juce::FloatVectorOperations::clear (left, count);
        juce::FloatVectorOperations::clear (right, count);
        return;
    }

    tsf_render_float (synth, interleaved.get(), count, 0);

    for (int i = 0; i < count; ++i)
    {
        left[i]  = interleaved[i * 2];
        right[i] = interleaved[i * 2 + 1];
    }
}
} // namespace zapada
