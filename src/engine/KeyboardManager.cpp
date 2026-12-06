#include "KeyboardManager.h"
#include "engine/Text.h"
#include "TrackKinds.h"
#include "plugins/LiveSynthPlugin.h"
#include <algorithm>
#include <limits>

namespace zapada
{
//==============================================================================
struct KeyboardManager::Connection
{
    std::unique_ptr<juce::MidiInput> input;
    juce::String recordId, identifier, name;
    te::EditItemID trackId, drumTrackId, activeTrackId;

    // Solo se escriben desde el hilo de mensajes. Las referencias mantienen vivo el instrumento
    // mientras el hilo MIDI todavía pueda estar usándolo.
    std::atomic<LiveSynthPlugin*> melodic { nullptr };
    std::atomic<LiveSynthPlugin*> drums { nullptr };
    te::Plugin::Ptr melodicRef, drumsRef;
    std::atomic<bool> drumTrackPending { false };

    // monitor MIDI: anillo chico que escribe el hilo MIDI y lee la interfaz
    static constexpr int monitorSize = 32;
    MidiMonitorEvent monitor[monitorSize];
    std::atomic<int> monitorCount { 0 };
    std::atomic<int> received { 0 };

    std::atomic<juce::uint32> lastNoteMs { 0 };
    std::atomic<float> lastVelocity { 0.0f };
    bool isVirtual = false;
};

//==============================================================================
KeyboardManager::KeyboardManager (te::Engine& e, BuiltInInstruments& bi, juce::File file)
    : engine (e), instruments (bi), registryFile (std::move (file))
{
    registry.loadFromFile (registryFile);
}

KeyboardManager::~KeyboardManager()
{
    stopTimer();
    closeAll();
}

void KeyboardManager::closeAll()
{
    std::vector<std::unique_ptr<Connection>> old;

    {
        const juce::ScopedLock sl (connectionsLock);
        old.swap (connections);
    }

    for (auto& c : old)
        if (c->input != nullptr)
            c->input->stop();

    old.clear();
    connected.clear();
}

void KeyboardManager::attachEdit (te::Edit* e)
{
    stopTimer();
    closeAll();
    edit = e;

    if (edit != nullptr)
    {
        edit->getTransport().ensureContextAllocated();
        sync();
        startTimer (1000);
    }

    if (onChanged)
        onChanged();
}

const KeyboardRecord* KeyboardManager::getRecord (const juce::String& recordId)
{
    return registry.findById (recordId);
}

KeyboardRecord* KeyboardManager::getMutableRecord (const juce::String& recordId)
{
    return registry.findById (recordId);
}

KeyboardManager::Connection* KeyboardManager::findConnection (const juce::String& recordId)
{
    for (auto& c : connections)
        if (c->recordId == recordId)
            return c.get();

    return nullptr;
}

//==============================================================================
te::AudioTrack* KeyboardManager::findOrCreateTrack (const KeyboardRecord& rec, const juce::String& deviceName, bool drums)
{
    if (edit == nullptr)
        return nullptr;

    const auto& tag = drums ? tags::drums : tags::keyboard;

    for (auto* t : te::getAudioTracks (*edit))
        if (t->state[tag].toString() == rec.id)
            return t;

    const int index = te::getAudioTracks (*edit).size();
    edit->ensureNumberOfAudioTracks (index + 1);

    if (auto* t = te::getAudioTracks (*edit)[index])
    {
        t->setName (drums ? deviceName + u8" · Batería"_s : deviceName);
        t->state.setProperty (tag, rec.id, nullptr);
        t->setColour (trackColour (rec.colourIndex));
        return t;
    }

    return nullptr;
}

te::AudioTrack* KeyboardManager::getTrack (const ConnectedKeyboard& k)
{
    if (edit != nullptr)
        for (auto* t : te::getAudioTracks (*edit))
            if (t->itemID == k.trackId)
                return t;

    return nullptr;
}

te::AudioTrack* KeyboardManager::getDrumTrack (const ConnectedKeyboard& k)
{
    if (edit != nullptr && k.drumTrackId.isValid())
        for (auto* t : te::getAudioTracks (*edit))
            if (t->itemID == k.drumTrackId)
                return t;

    return nullptr;
}

void KeyboardManager::applyInstrument (Connection& c, bool drums)
{
    const auto* rec = registry.findById (c.recordId);

    if (rec == nullptr || edit == nullptr)
        return;

    const auto id = drums ? c.drumTrackId : (c.activeTrackId.isValid() ? c.activeTrackId : c.trackId);
    te::AudioTrack* track = nullptr;

    for (auto* t : te::getAudioTracks (*edit))
        if (t->itemID == id)
            track = t;

    if (track == nullptr)
        return;

    juce::String instrumentId;

    if (drums)
        instrumentId = rec->drumKitId;
    else if (id != c.trackId && track->state[tags::instrument].toString().isNotEmpty())
        instrumentId = track->state[tags::instrument].toString();
    else
        instrumentId = rec->instrumentId.isEmpty() ? "piano" : rec->instrumentId;

    instruments.loadInto (*track, instrumentId);

    auto* synth = BuiltInInstruments::findSynth (*track);
    auto& slot = drums ? c.drums : c.melodic;
    auto& ref = drums ? c.drumsRef : c.melodicRef;

    // primero el puntero nuevo, después se suelta la referencia vieja
    slot = synth;
    ref = synth;
}

void KeyboardManager::ensureDrumTrack (Connection& c)
{
    if (c.drumTrackId.isValid() || edit == nullptr)
        return;

    const auto* rec = registry.findById (c.recordId);

    if (rec == nullptr)
        return;

    if (auto* t = findOrCreateTrack (*rec, c.name, true))
    {
        c.drumTrackId = t->itemID;

        for (auto& k : connected)
            if (k.recordId == c.recordId)
                k.drumTrackId = t->itemID;

        applyInstrument (c, true);

        if (onChanged)
            onChanged();
    }
}

//==============================================================================
void KeyboardManager::sync()
{
    if (edit == nullptr || inSync)
        return;

    const juce::ScopedValueSetter<bool> guard (inSync, true);

    const auto devices = juce::MidiInput::getAvailableDevices();

    // ¿cambió algo?
    int realConnections = 0;

    for (auto& c : connections)
        if (! c->isVirtual)
            ++realConnections;

    bool same = devices.size() == realConnections;

    for (auto& c : connections)
    {
        if (c->isVirtual || c->input != nullptr)
            continue;

        if (auto in = juce::MidiInput::openDevice (c->identifier, this))
        {
            in->start();
            const juce::ScopedLock sl (connectionsLock);
            c->input = std::move (in);
        }
    }

    for (int i = 0; same && i < devices.size(); ++i)
        same = std::any_of (connections.begin(), connections.end(),
                            [&] (auto& c) { return c->identifier == devices[i].identifier; });

    if (same)
        return;

    // 1) los que ya no están
    {
        std::vector<std::unique_ptr<Connection>> gone;

        {
            const juce::ScopedLock sl (connectionsLock);

            for (auto it = connections.begin(); it != connections.end();)
            {
                const bool stillThere = (*it)->isVirtual || std::any_of (devices.begin(), devices.end(),
                    [&] (const juce::MidiDeviceInfo& d) { return d.identifier == (*it)->identifier; });

                if (! stillThere)
                {
                    gone.push_back (std::move (*it));
                    it = connections.erase (it);
                }
                else
                {
                    ++it;
                }
            }
        }

        for (auto& g : gone)
        {
            if (g->input != nullptr)
                g->input->stop();

            connected.erase (std::remove_if (connected.begin(), connected.end(),
                                             [&] (const ConnectedKeyboard& k) { return k.recordId == g->recordId; }),
                             connected.end());
        }
    }

    // 2) los nuevos
    std::set<juce::String> inUse;

    for (auto& c : connections)
        inUse.insert (c->recordId);

    std::vector<KeyboardRecord> brandNew;

    for (auto& dev : devices)
    {
        if (std::any_of (connections.begin(), connections.end(),
                         [&] (auto& c) { return c->identifier == dev.identifier; }))
            continue;

        auto res = registry.resolve (dev.identifier, dev.name, inUse);
        inUse.insert (res.record->id);

        auto* track = findOrCreateTrack (*res.record, dev.name, false);

        if (track == nullptr)
            continue;

        if (res.record->instrumentId.isEmpty())
            res.record->instrumentId = "piano";

        auto conn = std::make_unique<Connection>();
        conn->recordId = res.record->id;
        conn->identifier = dev.identifier;
        conn->name = dev.name;
        conn->trackId = track->itemID;
        conn->activeTrackId = track->itemID;

        // ¿ya había una pista de pads de otra vez?
        for (auto* t : te::getAudioTracks (*edit))
            if (t->state[tags::drums].toString() == res.record->id)
                conn->drumTrackId = t->itemID;

        applyInstrument (*conn, false);

        if (conn->drumTrackId.isValid())
            applyInstrument (*conn, true);

        conn->input = juce::MidiInput::openDevice (dev.identifier, this);

        connected.push_back ({ conn->recordId, conn->identifier, conn->name, conn->trackId, conn->drumTrackId, conn->activeTrackId });

        auto* raw = conn.get();

        {
            const juce::ScopedLock sl (connectionsLock);
            connections.push_back (std::move (conn));
        }

        if (raw->input != nullptr)
            raw->input->start();

        if (res.isNew)
            brandNew.push_back (*res.record);
    }

    registry.saveToFile (registryFile);
    edit->restartPlayback();

    if (onChanged)
        onChanged();

    if (onNewKeyboard)
        for (auto& rec : brandNew)
            onNewKeyboard (rec);
}

//==============================================================================
void KeyboardManager::handleIncomingMidiMessage (juce::MidiInput* source, const juce::MidiMessage& m)
{
    // hilo MIDI
    Connection* conn = nullptr;

    {
        const juce::ScopedLock sl (connectionsLock);

        for (auto& c : connections)
            if (c->input.get() == source)
                conn = c.get();
    }

    if (conn != nullptr)
        route (*conn, m);
}

void KeyboardManager::route (Connection& c, const juce::MidiMessage& m)
{
    // solo lo que importa para tocar
    const bool playable = m.isNoteOnOrOff() || m.isController() || m.isPitchWheel()
                           || m.isChannelPressure() || m.isProgramChange()
                           || m.isAllNotesOff() || m.isAllSoundOff();

    auto log = [&c, &m] (MidiMonitorEvent::Route r)
    {
        const int n = juce::jmin (3, m.getRawDataSize());
        auto& e = c.monitor[c.monitorCount.load() % Connection::monitorSize];
        e.size = n;
        std::memcpy (e.bytes, m.getRawData(), (size_t) n);
        e.route = r;
        e.timeMs = juce::Time::getMillisecondCounter();
        ++c.monitorCount;
    };

    ++c.received;

    if (! playable)
    {
        if (! m.isActiveSense() && ! m.isMidiClock() && ! m.isSysEx())
            log (MidiMonitorEvent::Route::ignored);

        return;
    }

    const auto recordId = c.recordId;

    if (m.isNoteOn())
    {
        c.lastNoteMs = juce::Time::getMillisecondCounter();
        c.lastVelocity = m.getFloatVelocity();
    }

    // PROG CHANGE: elige uno de los 16 favoritos
    if (m.isProgramChange())
    {
        const int pc = m.getProgramChangeNumber();

        log (MidiMonitorEvent::Route::programChange);

        if (pc >= 0 && pc < 16)
            juce::MessageManager::callAsync ([this, recordId, pc]
            {
                if (auto* rec = registry.findById (recordId))
                    if (pc < rec->favourites.size())
                        setInstrument (recordId, rec->favourites[pc]);
            });

        return;
    }

    // perillas K1-K8
    if (m.isController() && m.getControllerNumber() >= 70 && m.getControllerNumber() <= 77 && m.getChannel() != 10)
    {
        const int knob = m.getControllerNumber() - 70;
        const float value = (float) m.getControllerValue() / 127.0f;
        log (MidiMonitorEvent::Route::knob);

        juce::MessageManager::callAsync ([this, recordId, knob, value]
        {
            if (onKnob)
                onKnob (recordId, knob, value);
        });

        return;
    }

    const bool drum = m.getChannel() == 10;
    log (drum ? MidiMonitorEvent::Route::pads : MidiMonitorEvent::Route::keys);

    if (drum && c.drums.load() == nullptr)
    {
        // primera vez que suenan los pads: se crea la pista de batería y recién ahí se toca
        juce::MessageManager::callAsync ([this, recordId, m]
        {
            auto* conn = findConnection (recordId);

            if (conn == nullptr)
                return;

            ensureDrumTrack (*conn);

            if (auto* p = conn->drums.load())
                p->pushLiveMidi (m);

            if (onMidi && conn->drumTrackId.isValid())
                onMidi (conn->drumTrackId, m, std::numeric_limits<double>::quiet_NaN());
        });

        return;
    }

    auto* plugin = (drum ? c.drums : c.melodic).load();

    if (plugin != nullptr)
        plugin->pushLiveMidi (m);

    if (onMidi)
    {
        double editSeconds = std::numeric_limits<double>::quiet_NaN();

        if (plugin != nullptr && (m.isNoteOnOrOff() || m.isController() || m.isPitchWheel()))
        {
            double t = 0.0;
            const double latency = getOutputLatency ? getOutputLatency() : 0.0;

            // el sello de tiempo de JUCE está en segundos de la misma hora real que usa el plugin;
            // si viene en otra escala (o vacío) se usa la hora de llegada
            const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
            double stamp = m.getTimeStamp();

            if (stamp <= 0.0 || std::abs (stamp - now) > 0.25)
                stamp = now;

            if (plugin->getTimelineTimeFor (stamp, latency, t))
                editSeconds = t;
        }

        onMidi (drum ? c.drumTrackId : (c.activeTrackId.isValid() ? c.activeTrackId : c.trackId), m, editSeconds);
    }
}

void KeyboardManager::simulateMessage (const juce::String& recordId, const juce::MidiMessage& m)
{
    if (auto* c = findConnection (recordId))
        route (*c, m);
}

te::AudioTrack* KeyboardManager::getActiveTrack (const ConnectedKeyboard& k)
{
    const auto id = k.activeTrackId.isValid() ? k.activeTrackId : k.trackId;

    if (edit != nullptr)
        for (auto* t : te::getAudioTracks (*edit))
            if (t->itemID == id)
                return t;

    return nullptr;
}

const ConnectedKeyboard* KeyboardManager::findKeyboardFor (te::EditItemID track) const
{
    for (auto& k : connected)
        if ((k.activeTrackId.isValid() ? k.activeTrackId : k.trackId) == track || k.drumTrackId == track)
            return &k;

    return nullptr;
}

void KeyboardManager::setActiveTrack (const juce::String& recordId, te::AudioTrack* track)
{
    auto* c = findConnection (recordId);

    if (c == nullptr)
        return;

    c->activeTrackId = track != nullptr ? track->itemID : c->trackId;

    for (auto& k : connected)
        if (k.recordId == recordId)
            k.activeTrackId = c->activeTrackId;

    applyInstrument (*c, false);

    if (onChanged)
        onChanged();
}

void KeyboardManager::releaseTrack (te::EditItemID id)
{
    for (auto& c : connections)
    {
        if (c->activeTrackId == id && c->trackId != id)
            setActiveTrack (c->recordId, nullptr);

        if (c->drumTrackId == id)
        {
            c->drums = nullptr;
            c->drumsRef = nullptr;
            c->drumTrackId = {};

            for (auto& k : connected)
                if (k.recordId == c->recordId)
                    k.drumTrackId = {};
        }
    }
}

juce::String KeyboardManager::addVirtualKeyboard (const juce::String& name)
{
    if (edit == nullptr)
        return {};

    std::set<juce::String> inUse;

    for (auto& c : connections)
        inUse.insert (c->recordId);

    auto res = registry.resolve ("virtual:" + name, name, inUse);
    auto* track = findOrCreateTrack (*res.record, name, false);

    if (track == nullptr)
        return {};

    if (res.record->instrumentId.isEmpty())
        res.record->instrumentId = "piano";

    auto conn = std::make_unique<Connection>();
    conn->isVirtual = true;
    conn->recordId = res.record->id;
    conn->identifier = "virtual:" + name;
    conn->name = name;
    conn->trackId = track->itemID;
    conn->activeTrackId = track->itemID;

    for (auto* t : te::getAudioTracks (*edit))
        if (t->state[tags::drums].toString() == res.record->id)
            conn->drumTrackId = t->itemID;

    applyInstrument (*conn, false);

    if (conn->drumTrackId.isValid())
        applyInstrument (*conn, true);

    connected.push_back ({ conn->recordId, conn->identifier, conn->name, conn->trackId, conn->drumTrackId, conn->activeTrackId });

    {
        const juce::ScopedLock sl (connectionsLock);
        connections.push_back (std::move (conn));
    }

    edit->restartPlayback();

    if (onChanged)
        onChanged();

    return res.record->id;
}

float KeyboardManager::getActivity (const juce::String& recordId) const
{
    const juce::ScopedLock sl (const_cast<juce::CriticalSection&> (connectionsLock));

    for (auto& c : connections)
        if (c->recordId == recordId)
        {
            const auto age = (float) (juce::Time::getMillisecondCounter() - c->lastNoteMs.load());
            return juce::jlimit (0.0f, 1.0f, c->lastVelocity.load() * (1.0f - age / 450.0f));
        }

    return 0.0f;
}

//==============================================================================
void KeyboardManager::setInstrument (const juce::String& recordId, const juce::String& instrumentId)
{
    auto* c = findConnection (recordId);

    if (c != nullptr && c->activeTrackId.isValid() && c->activeTrackId != c->trackId && edit != nullptr)
    {
        // el teclado está tocando en una pista de instrumento aparte: el cambio es de esa pista
        for (auto* t : te::getAudioTracks (*edit))
            if (t->itemID == c->activeTrackId)
                t->state.setProperty (tags::instrument, instrumentId, nullptr);
    }
    else
    {
        registry.setInstrument (recordId, instrumentId);
        registry.saveToFile (registryFile);
    }

    if (c != nullptr)
        applyInstrument (*c, false);

    if (onChanged)
        onChanged();
}

void KeyboardManager::setDrumKit (const juce::String& recordId, const juce::String& kitId)
{
    registry.setDrumKit (recordId, kitId);
    registry.saveToFile (registryFile);

    if (auto* c = findConnection (recordId))
        if (c->drumTrackId.isValid())
            applyInstrument (*c, true);

    if (onChanged)
        onChanged();
}

void KeyboardManager::setFavourite (const juce::String& recordId, int slot, const juce::String& instrumentId)
{
    registry.setFavourite (recordId, slot, instrumentId);
    registry.saveToFile (registryFile);
}

//==============================================================================
juce::String MidiMonitorEvent::describe() const
{
    if (size <= 0)
        return {};

    const juce::MidiMessage m (bytes, size, 0.0);
    juce::String s;

    if (m.isNoteOn())               s << "Nota " << juce::MidiMessage::getMidiNoteName (m.getNoteNumber(), true, true, 4) << " (vel " << m.getVelocity() << ")";
    else if (m.isNoteOff())         s << "Suelta " << juce::MidiMessage::getMidiNoteName (m.getNoteNumber(), true, true, 4);
    else if (m.isProgramChange())   s << "PROG CHANGE " << m.getProgramChangeNumber();
    else if (m.isController())      s << "CC " << m.getControllerNumber() << " = " << m.getControllerValue();
    else if (m.isPitchWheel())      s << "Pitch bend " << (m.getPitchWheelValue() - 8192);
    else if (m.isChannelPressure()) s << "Aftertouch " << m.getChannelPressureValue();
    else                            s << juce::String::toHexString (bytes, size);

    if (m.getChannel() > 0)
        s << u8"  ·  canal "_s << m.getChannel();

    switch (route)
    {
        case Route::keys:           s << u8"  →  teclas"_s; break;
        case Route::pads:           s << u8"  →  pads (batería)"_s; break;
        case Route::knob:           s << u8"  →  perilla K"_s << (m.getControllerNumber() - 69); break;
        case Route::programChange:  s << u8"  →  cambia instrumento"_s; break;
        case Route::ignored:        s << u8"  (no se usa)"_s; break;
        case Route::none:           break;
    }

    return s;
}

std::vector<MidiMonitorEvent> KeyboardManager::getRecentMessages (const juce::String& recordId, int max) const
{
    std::vector<MidiMonitorEvent> out;
    const juce::ScopedLock sl (const_cast<juce::CriticalSection&> (connectionsLock));

    for (auto& c : connections)
    {
        if (c->recordId != recordId)
            continue;

        const int count = c->monitorCount.load();

        for (int i = count - 1; i >= 0 && i >= count - juce::jmin (max, Connection::monitorSize); --i)
            out.push_back (c->monitor[i % Connection::monitorSize]);
    }

    return out;
}

LiveSynthPlugin* KeyboardManager::getKeysSynth (const juce::String& recordId)
{
    auto* c = findConnection (recordId);
    return c != nullptr ? c->melodic.load() : nullptr;
}

LiveSynthPlugin* KeyboardManager::getPadsSynth (const juce::String& recordId)
{
    auto* c = findConnection (recordId);
    return c != nullptr ? c->drums.load() : nullptr;
}

KeyboardStatus KeyboardManager::getStatus (const juce::String& recordId)
{
    KeyboardStatus st;
    auto* c = findConnection (recordId);

    if (c == nullptr)
        return st;

    st.portOpen = c->isVirtual || c->input != nullptr;
    st.messages = c->received.load();

    if (auto* p = c->melodic.load())
    {
        st.keysReady = p->hasInstrument();
        st.keysReceived = p->getLiveMessagesReceived();
        st.keysPlayed = p->getLiveMessagesPlayed();
        st.keysBlocks = p->getBlocksRendered();
        st.keysPeak = p->getRecentPeak();
    }

    if (auto* p = c->drums.load())
        st.padsReady = p->hasInstrument();

    for (auto& k : connected)
    {
        if (k.recordId != recordId)
            continue;

        if (auto* t = getActiveTrack (k))
        {
            if (auto* v = t->getVolumePlugin())
                st.keysVolume = v->getSliderPos();

            st.keysMuted = t->isMuted (true);
            st.keysSound = t->state[tags::instrument].toString();
        }
    }

    if (auto* rec = registry.findById (recordId))
        if (st.keysSound.isEmpty())
            st.keysSound = rec->instrumentId;

    return st;
}
} // namespace zapada
