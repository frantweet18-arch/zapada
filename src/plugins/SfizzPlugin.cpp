#include "SfizzPlugin.h"
#include <sfizz.hpp>

namespace zapada
{
const char* SfizzPlugin::xmlTypeName = "zapadaSfizz";

SfizzPlugin::SfizzPlugin (te::PluginCreationInfo info)
    : LiveSynthPlugin (info)
{
    sfzPath.referTo (state, "sfzPath", getUndoManager());
    gainDb.referTo (state, "zapadaGain", getUndoManager(), 0.0f);
    synth = std::make_unique<sfz::Sfizz>();
    synth->setNumVoices (96);
    synth->setSampleRate ((float) sampleRate);
    synth->setSamplesPerBlock (maxBlock);
}

SfizzPlugin::~SfizzPlugin()
{
    notifyListenersOfDeletion();
}

juce::File SfizzPlugin::getSfzFile() const
{
    return fromPortablePath (sfzPath.get());
}

bool SfizzPlugin::loadPath (const juce::File& file)
{
    if (! file.existsAsFile())
    {
        loaded = false;
        return false;
    }

    if (loaded.load() && loadedFile == file.getFullPathName())
        return true;

    // sfizz lee los samples en segundo plano; la carga del .sfz en sí es rápida
    auto fresh = std::make_unique<sfz::Sfizz>();
    fresh->setNumVoices (96);
    fresh->setSampleRate ((float) sampleRate);
    fresh->setSamplesPerBlock (maxBlock);

    const bool ok = fresh->loadSfzFile (file.getFullPathName().toStdString()) && fresh->getNumRegions() > 0;

    if (! ok)
        return false;

    {
        const juce::ScopedLock sl (lock);
        std::swap (synth, fresh);
        loadedFile = file.getFullPathName();
        loaded = true;
    }

    // el instrumento anterior se destruye afuera del lock
    fresh.reset();
    return true;
}

bool SfizzPlugin::loadSfz (const juce::File& file)
{
    if (! loadPath (file))
        return false;

    sfzPath = toPortablePath (file);
    return true;
}

void SfizzPlugin::prepareVoices (double sr, int block)
{
    synth->setSampleRate ((float) sr);
    synth->setSamplesPerBlock (block);
    synth->allSoundOff();

    if (! loaded.load() && sfzPath.get().isNotEmpty())
    {
        const juce::ScopedUnlock su (lock);
        loadPath (getSfzFile());
    }
}

void SfizzPlugin::restorePluginStateFromValueTree (const juce::ValueTree& v)
{
    te::copyPropertiesToCachedValues (v, sfzPath, gainDb, brightness);

    if (sfzPath.get().isNotEmpty())
        loadPath (getSfzFile());
}

void SfizzPlugin::allSoundOff()
{
    synth->allSoundOff();
}

void SfizzPlugin::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn())                   synth->noteOn (0, m.getNoteNumber(), m.getVelocity());
    else if (m.isNoteOff())             synth->noteOff (0, m.getNoteNumber(), m.getVelocity());
    else if (m.isAllNotesOff() || m.isAllSoundOff())
        synth->allSoundOff();
    else if (m.isController())          synth->cc (0, m.getControllerNumber(), m.getControllerValue());
    else if (m.isPitchWheel())          synth->pitchWheel (0, m.getPitchWheelValue() - 8192);
    else if (m.isChannelPressure())     synth->channelAftertouch (0, m.getChannelPressureValue());
}

void SfizzPlugin::renderVoices (float* left, float* right, int count)
{
    float* outs[2] = { left, right };
    synth->renderBlock (outs, (size_t) count, 1);

    const float g = juce::Decibels::decibelsToGain (gainDb.get());

    if (std::abs (g - 1.0f) > 0.001f)
    {
        juce::FloatVectorOperations::multiply (left, g, count);
        juce::FloatVectorOperations::multiply (right, g, count);
    }
}
} // namespace zapada
