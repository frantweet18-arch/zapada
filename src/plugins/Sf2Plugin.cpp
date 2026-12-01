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

    if (auto it = masters.find (key); it != masters.end())
        return it->second;

    tsf* font = nullptr;

    if (file.existsAsFile())
    {
        juce::MemoryBlock data;

        if (file.loadFileAsData (data))
            font = tsf_load_memory (data.getData(), (int) data.getSize());
    }

    masters[key] = font;
    return font;
}
} // namespace

Sf2Plugin::Sf2Plugin (te::PluginCreationInfo info)
    : te::Plugin (info)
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

te::Plugin::BusLayout Sf2Plugin::getBusses() const
{
    return BusLayout::singleStereoInOut();
}

int Sf2Plugin::getPresetCount() const
{
    return synth != nullptr ? tsf_get_presetcount (synth) : 0;
}

bool Sf2Plugin::openAndApply()
{
    const juce::File file (sf2Path.get());
    auto* master = getMasterFont (file);

    if (master == nullptr)
        return false;

    const juce::ScopedLock sl (lock);

    if (synth == nullptr)
    {
        synth = tsf_copy (master);

        if (synth == nullptr)
            return false;

        tsf_set_max_voices (synth, 64);
        tsf_set_output (synth, TSF_STEREO_UNWEAVED, juce::roundToInt (sampleRate), -9.0f);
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
    sf2Path = sf2.getFullPathName();
    bankNumber = bank;
    programNumber = program;
    return openAndApply();
}

void Sf2Plugin::initialise (const te::PluginInitialisationInfo& info)
{
    {
        const juce::ScopedLock sl (lock);
        sampleRate = info.sampleRate;
        blockSize = juce::jmax (64, info.blockSizeSamples);
        scratch.calloc ((size_t) blockSize * 2);

        if (synth != nullptr)
            tsf_set_output (synth, TSF_STEREO_UNWEAVED, juce::roundToInt (sampleRate), -9.0f);
    }

    if (sf2Path.get().isNotEmpty() && ! loaded.load())
        openAndApply();
}

void Sf2Plugin::deinitialise()
{
    const juce::ScopedLock sl (lock);

    if (synth != nullptr)
        tsf_note_off_all (synth);
}

void Sf2Plugin::restorePluginStateFromValueTree (const juce::ValueTree& v)
{
    te::copyPropertiesToCachedValues (v, sf2Path, bankNumber, programNumber);

    if (sf2Path.get().isNotEmpty())
        openAndApply();
}

void Sf2Plugin::pushLiveMidi (const juce::MidiMessage& m)
{
    const int n = m.getRawDataSize();

    if (n < 1 || n > 3)
        return;

    int start1, size1, start2, size2;
    liveFifo.prepareToWrite (1, start1, size1, start2, size2);

    if (size1 > 0)
    {
        auto& r = liveBuffer[start1];
        r.size = (juce::uint8) n;
        std::memcpy (r.bytes, m.getRawData(), (size_t) n);
        liveFifo.finishedWrite (1);
    }
}

bool Sf2Plugin::getTimelineTimeFor (double wallSeconds, double outputLatencySeconds, double& editSeconds) const
{
    if (! clockPlaying.load())
        return false;

    const double w = clockWall.load();

    if (juce::Time::getMillisecondCounterHiRes() * 0.001 - w > 0.5)    // el audio no corre
        return false;

    editSeconds = clockEdit.load() + (wallSeconds - w) - outputLatencySeconds;
    return true;
}

void Sf2Plugin::handleMessage (const juce::MidiMessage& m)
{
    if (m.isNoteOn())                   tsf_channel_note_on (synth, 0, m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff())             tsf_channel_note_off (synth, 0, m.getNoteNumber());
    else if (m.isController())          tsf_channel_midi_control (synth, 0, m.getControllerNumber(), m.getControllerValue());
    else if (m.isPitchWheel())          tsf_channel_set_pitchwheel (synth, 0, m.getPitchWheelValue());
    else if (m.isAllSoundOff())         tsf_channel_sounds_off_all (synth, 0);
    else if (m.isAllNotesOff())         tsf_channel_note_off_all (synth, 0);
}

void Sf2Plugin::renderSegment (juce::AudioBuffer<float>& dest, int destStart, int count)
{
    if (count <= 0)
        return;

    tsf_render_float (synth, scratch.get(), count, 0);

    // salida "unweaved": primero todo el canal izquierdo y después todo el derecho
    if (dest.getNumChannels() >= 1)
        dest.copyFrom (0, destStart, scratch.get(), count);

    if (dest.getNumChannels() >= 2)
        dest.copyFrom (1, destStart, scratch.get() + count, count);
}

void Sf2Plugin::applyToBuffer (const te::PluginRenderContext& fc)
{
    if (fc.destBuffer == nullptr)
        return;

    const juce::ScopedLock sl (lock);

    clockPlaying = fc.isPlaying && ! fc.isRendering;

    if (clockPlaying.load())
    {
        clockWall = juce::Time::getMillisecondCounterHiRes() * 0.001;
        clockEdit = fc.editTime.getStart().inSeconds();
    }

    const int numSamples = fc.bufferNumSamples;
    auto& dest = *fc.destBuffer;

    for (int ch = 0; ch < dest.getNumChannels(); ++ch)
        dest.clear (ch, fc.bufferStartSample, numSamples);

    if (synth == nullptr || ! loaded.load() || numSamples <= 0 || numSamples > blockSize)
        return;

    // lo que se está tocando en vivo entra al principio del bloque
    {
        int start1, size1, start2, size2;
        liveFifo.prepareToRead (liveFifo.getNumReady(), start1, size1, start2, size2);

        auto drain = [this] (int start, int count)
        {
            for (int i = start; i < start + count; ++i)
                handleMessage (juce::MidiMessage (liveBuffer[i].bytes, liveBuffer[i].size, 0.0));
        };

        drain (start1, size1);
        drain (start2, size2);
        liveFifo.finishedRead (size1 + size2);
    }

    int pos = 0;

    if (fc.bufferForMidiMessages != nullptr)
    {
        if (fc.bufferForMidiMessages->isAllNotesOff)
            tsf_channel_sounds_off_all (synth, 0);

        for (auto& m : *fc.bufferForMidiMessages)
        {
            const int at = juce::jlimit (pos, numSamples, juce::roundToInt (m.getTimeStamp() * sampleRate));

            renderSegment (dest, fc.bufferStartSample + pos, at - pos);
            pos = at;

            handleMessage (m);
        }
    }

    renderSegment (dest, fc.bufferStartSample + pos, numSamples - pos);
}
} // namespace zapada
