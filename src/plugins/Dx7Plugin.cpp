#include "Dx7Plugin.h"

namespace zapada
{
const char* Dx7Plugin::xmlTypeName = "zapadaDx7";

// El DX7 suena fuerte: con esto queda parejo con los pianos y el banco GM
static constexpr float dx7Gain = 0.42f;

Dx7Plugin::Dx7Plugin (te::PluginCreationInfo info)
    : LiveSynthPlugin (info)
{
    patchData.referTo (state, "dx7Patch", getUndoManager());
    voiceName.referTo (state, "dx7Name", getUndoManager());
    applyStoredPatch();
}

Dx7Plugin::~Dx7Plugin()
{
    notifyListenersOfDeletion();
}

void Dx7Plugin::applyStoredPatch()
{
    juce::MemoryBlock mb;

    if (! mb.fromBase64Encoding (patchData.get()) || mb.getSize() != (size_t) Dx7Engine::patchSize)
        return;

    Dx7Engine::Patch p;
    std::memcpy (p.data(), mb.getData(), p.size());

    const juce::ScopedLock sl (lock);
    engine.setPatch (p);
    loaded = true;
}

void Dx7Plugin::setVoice (const Dx7Engine::Voice& v)
{
    patchData = juce::MemoryBlock (v.patch.data(), v.patch.size()).toBase64Encoding();
    voiceName = juce::String (v.name);
    applyStoredPatch();
}

void Dx7Plugin::restorePluginStateFromValueTree (const juce::ValueTree& v)
{
    te::copyPropertiesToCachedValues (v, patchData, voiceName, brightness);
    applyStoredPatch();
}

void Dx7Plugin::prepareVoices (double sr, int)
{
    engine.prepare (sr);
    juce::MemoryBlock mb;

    if (mb.fromBase64Encoding (patchData.get()) && mb.getSize() == (size_t) Dx7Engine::patchSize)
    {
        Dx7Engine::Patch p;
        std::memcpy (p.data(), mb.getData(), p.size());
        engine.setPatch (p);
    }
}

void Dx7Plugin::allSoundOff()
{
    engine.allSoundOff();
}

void Dx7Plugin::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn())                   engine.noteOn (m.getNoteNumber(), m.getVelocity());
    else if (m.isNoteOff())             engine.noteOff (m.getNoteNumber());
    else if (m.isAllSoundOff())         engine.allSoundOff();
    else if (m.isAllNotesOff())         engine.allNotesOff();
    else if (m.isController())          engine.controller (m.getControllerNumber(), m.getControllerValue());
    else if (m.isPitchWheel())          engine.pitchBend (m.getPitchWheelValue());
    else if (m.isChannelPressure())     engine.channelPressure (m.getChannelPressureValue());
}

void Dx7Plugin::renderVoices (float* left, float* right, int count)
{
    engine.render (left, count);
    juce::FloatVectorOperations::multiply (left, dx7Gain, count);
    juce::FloatVectorOperations::copy (right, left, count);
}

//==============================================================================
const std::vector<Dx7Library::Entry>& Dx7Library::get()
{
    static const std::vector<Entry> entries = []
    {
        std::vector<Entry> out;
        auto folder = getBundledResourcesFolder().getChildFile ("dx7");
        auto files = folder.findChildFiles (juce::File::findFiles, false, "*.syx");
        files.sort();

        for (auto& f : files)
        {
            juce::MemoryBlock mb;

            if (! f.loadFileAsData (mb))
                continue;

            std::vector<Dx7Engine::Voice> voices;

            if (! Dx7Engine::readCartridge ((const uint8_t*) mb.getData(), mb.getSize(), voices))
                continue;

            const auto cart = f.getFileNameWithoutExtension().toUpperCase();

            for (size_t i = 0; i < voices.size(); ++i)
            {
                // "BRASS   1" -> "BRASS 1" (el DX7 rellena los nombres con espacios)
                auto name = juce::String (voices[i].name).trim();

                while (name.contains ("  "))
                    name = name.replace ("  ", " ");

                out.push_back ({ "dx7:" + f.getFileNameWithoutExtension().toLowerCase() + ":" + juce::String ((int) i),
                                 cart, name, voices[i] });
            }
        }

        return out;
    }();

    return entries;
}

const Dx7Library::Entry* Dx7Library::find (const juce::String& id)
{
    for (auto& e : get())
        if (e.id == id)
            return &e;

    return nullptr;
}
} // namespace zapada
