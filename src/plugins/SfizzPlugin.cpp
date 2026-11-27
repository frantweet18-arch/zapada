#include "SfizzPlugin.h"
#include <sfizz.hpp>

namespace zapada
{
const char* SfizzPlugin::xmlTypeName = "zapadaSfizz";

SfizzPlugin::SfizzPlugin (te::PluginCreationInfo info)
    : te::Plugin (info)
{
    sfzPath.referTo (state, "sfzPath", getUndoManager());
    synth = std::make_unique<sfz::Sfizz>();
    synth->setNumVoices (64);
}

SfizzPlugin::~SfizzPlugin()
{
    notifyListenersOfDeletion();
}

te::Plugin::BusLayout SfizzPlugin::getBusses() const
{
    return BusLayout::singleStereoInOut();
}

juce::File SfizzPlugin::getSfzFile() const
{
    return juce::File (sfzPath.get());
}

bool SfizzPlugin::loadSfz (const juce::File& file)
{
    if (! file.existsAsFile())
        return false;

    const juce::ScopedLock sl (lock);
    synth->setSampleRate ((float) sampleRate);
    synth->setSamplesPerBlock (blockSize);

    const bool ok = synth->loadSfzFile (file.getFullPathName().toStdString());
    loaded = ok && synth->getNumRegions() > 0;

    if (loaded)
        sfzPath = file.getFullPathName();

    return loaded;
}

void SfizzPlugin::initialise (const te::PluginInitialisationInfo& info)
{
    {
        const juce::ScopedLock sl (lock);
        sampleRate = info.sampleRate;
        blockSize = juce::jmax (64, info.blockSizeSamples);
        scratchL.calloc ((size_t) blockSize);
        scratchR.calloc ((size_t) blockSize);
        synth->setSampleRate ((float) sampleRate);
        synth->setSamplesPerBlock (blockSize);
        synth->allSoundOff();
    }

    // Si ya había un instrumento guardado en el estado, se recarga con el nuevo sample rate.
    if (sfzPath.get().isNotEmpty() && ! loaded.load())
        loadSfz (getSfzFile());
}

void SfizzPlugin::deinitialise()
{
    const juce::ScopedLock sl (lock);
    synth->allSoundOff();
}

void SfizzPlugin::restorePluginStateFromValueTree (const juce::ValueTree& v)
{
    te::copyPropertiesToCachedValues (v, sfzPath);

    if (sfzPath.get().isNotEmpty())
        loadSfz (getSfzFile());
}

void SfizzPlugin::applyToBuffer (const te::PluginRenderContext& fc)
{
    if (fc.destBuffer == nullptr)
        return;

    const juce::ScopedLock sl (lock);

    const int numSamples = fc.bufferNumSamples;
    auto& dest = *fc.destBuffer;

    for (int ch = 0; ch < dest.getNumChannels(); ++ch)
        dest.clear (ch, fc.bufferStartSample, numSamples);

    if (! loaded.load() || numSamples <= 0 || numSamples > blockSize)
        return;

    if (fc.bufferForMidiMessages != nullptr)
    {
        if (fc.bufferForMidiMessages->isAllNotesOff)
            synth->allSoundOff();

        for (auto& m : *fc.bufferForMidiMessages)
        {
            const int delay = juce::jlimit (0, numSamples - 1,
                                            juce::roundToInt (m.getTimeStamp() * sampleRate));

            if (m.isNoteOn())                   synth->noteOn (delay, m.getNoteNumber(), m.getVelocity());
            else if (m.isNoteOff())             synth->noteOff (delay, m.getNoteNumber(), m.getVelocity());
            else if (m.isController())          synth->cc (delay, m.getControllerNumber(), m.getControllerValue());
            else if (m.isPitchWheel())          synth->pitchWheel (delay, m.getPitchWheelValue() - 8192);
            else if (m.isChannelPressure())     synth->channelAftertouch (delay, m.getChannelPressureValue());
            else if (m.isAllNotesOff() || m.isAllSoundOff())
                synth->allSoundOff();
        }
    }

    float* outs[2] = { scratchL.get(), scratchR.get() };
    synth->renderBlock (outs, (size_t) numSamples, 1);

    if (dest.getNumChannels() >= 1)
        dest.copyFrom (0, fc.bufferStartSample, outs[0], numSamples);
    if (dest.getNumChannels() >= 2)
        dest.copyFrom (1, fc.bufferStartSample, outs[1], numSamples);
}
} // namespace zapada
