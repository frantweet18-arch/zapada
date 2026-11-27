#include "KeyboardManager.h"
#include <algorithm>

namespace zapada
{
static const juce::Identifier keyboardProp ("zapadaKeyboard");

KeyboardManager::KeyboardManager (te::Engine& e, te::Edit& ed, BuiltInInstruments& bi, juce::File file)
    : engine (e), edit (ed), instruments (bi), registryFile (std::move (file))
{
    registry.loadFromFile (registryFile);
    engine.getDeviceManager().addChangeListener (this);
    startTimer (2000);
    sync();
}

KeyboardManager::~KeyboardManager()
{
    stopTimer();
    engine.getDeviceManager().removeChangeListener (this);
}

const KeyboardRecord* KeyboardManager::getRecord (const juce::String& recordId)
{
    return registry.findById (recordId);
}

te::AudioTrack* KeyboardManager::findOrCreateTrack (const KeyboardRecord& rec, const juce::String& deviceName)
{
    for (auto* t : te::getAudioTracks (edit))
        if (t->state[keyboardProp].toString() == rec.id)
            return t;

    const int index = te::getAudioTracks (edit).size();
    edit.ensureNumberOfAudioTracks (index + 1);

    if (auto* t = te::getAudioTracks (edit)[index])
    {
        t->setName (deviceName);
        t->state.setProperty (keyboardProp, rec.id, nullptr);
        return t;
    }

    return nullptr;
}

te::AudioTrack* KeyboardManager::getTrack (const ConnectedKeyboard& k)
{
    for (auto* t : te::getAudioTracks (edit))
        if (t->itemID == k.trackId)
            return t;

    return nullptr;
}

void KeyboardManager::sync()
{
    edit.getTransport().ensureContextAllocated();

    // qué teclados físicos hay ahora: (id de dispositivo, nombre)
    std::vector<std::pair<juce::String, juce::String>> present;

    for (auto& dev : engine.getDeviceManager().getMidiInDevices())
        if (dynamic_cast<te::PhysicalMidiInputDevice*> (dev.get()) != nullptr)
            present.emplace_back (dev->getDeviceID(), dev->getName());

    // ¿cambió algo?
    bool same = present.size() == connected.size();

    for (size_t i = 0; same && i < present.size(); ++i)
        same = connected[i].deviceId == present[i].first;

    if (same)
        return;

    std::vector<ConnectedKeyboard> next;
    std::set<juce::String> inUse;
    std::vector<KeyboardRecord> brandNew;

    for (auto& [deviceId, name] : present)
    {
        // si ya estaba conectado, se mantiene tal cual
        auto existing = std::find_if (connected.begin(), connected.end(),
                                      [&] (const ConnectedKeyboard& c) { return c.deviceId == deviceId; });

        if (existing != connected.end())
        {
            inUse.insert (existing->recordId);
            next.push_back (*existing);
            continue;
        }

        auto res = registry.resolve (deviceId, name, inUse);
        inUse.insert (res.record->id);

        auto* track = findOrCreateTrack (*res.record, name);

        if (track == nullptr)
            continue;

        if (res.record->instrumentId.isEmpty())
            res.record->instrumentId = "piano";   // por defecto, si no eligen nada

        instruments.loadInto (*track, res.record->instrumentId);

        // la entrada MIDI va a la pista de este teclado, y se escucha siempre
        for (auto* instance : edit.getAllInputDevices())
            if (instance->getInputDevice().getDeviceID() == deviceId)
            {
                instance->getInputDevice().setMonitorMode (te::InputDevice::MonitorMode::on);
                instance->getInputDevice().setEnabled (true);
                [[maybe_unused]] auto r = instance->setTarget (track->itemID, true, &edit.getUndoManager(), 0);
                instance->setRecordingEnabled (track->itemID, true);
            }

        next.push_back ({ res.record->id, deviceId, name, track->itemID });

        if (res.isNew)
            brandNew.push_back (*res.record);
    }

    connected = std::move (next);
    registry.saveToFile (registryFile);
    edit.restartPlayback();

    if (onChanged)
        onChanged();

    if (onNewKeyboard)
        for (auto& rec : brandNew)
            onNewKeyboard (rec);
}

void KeyboardManager::setInstrument (const juce::String& recordId, const juce::String& instrumentId)
{
    registry.setInstrument (recordId, instrumentId);
    registry.saveToFile (registryFile);

    for (auto& k : connected)
        if (k.recordId == recordId)
            if (auto* t = getTrack (k))
            {
                instruments.loadInto (*t, instrumentId);
                edit.restartPlayback();
            }

    if (onChanged)
        onChanged();
}
} // namespace zapada
