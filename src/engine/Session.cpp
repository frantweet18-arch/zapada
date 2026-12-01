#include "Session.h"
#include "engine/Text.h"
#include "plugins/LimiterPlugin.h"
#include "plugins/Sf2Plugin.h"
#include <algorithm>
#include <cmath>

namespace zapada
{
namespace
{
const juce::Identifier armedProp ("zapadaArmed");
const juce::Identifier busProp ("zapadaBus");
}

//==============================================================================
static juce::File& testRoot() { static juce::File f; return f; }

void Session::setRootFolderForTests (const juce::File& f)
{
    testRoot() = f;
}

juce::File Session::getAppDataFolder()
{
    if (testRoot() != juce::File())
        return testRoot().getChildFile ("appdata");

    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Zapada");
}

juce::File Session::getProjectsFolder()
{
    if (testRoot() != juce::File())
        return testRoot().getChildFile ("proyectos");

    return juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("Zapada");
}

Session::Session (te::Engine& e)
    : engine (e),
      instruments (e),
      keyboards (e, instruments, getAppDataFolder().getChildFile ("teclados.json"))
{
    keyboards.onMidi = [this] (te::EditItemID track, const juce::MidiMessage& m, double t) { capture.add (track, m, t); };
    keyboards.getOutputLatency = [this] { return outputLatencySeconds(); };
    keyboards.onKnob = [this] (const juce::String& id, int knob, float v) { handleKnob (id, knob, v); };
    keyboards.onChanged = [this] { if (onTracksChanged) onTracksChanged(); };

    loadSettings();

    const auto last = getAppDataFolder().getChildFile ("ultimo-proyecto.txt").loadFileAsString().trim();

    if (last.isNotEmpty() && juce::File (last).existsAsFile() && openProject (juce::File (last)))
        {}
    else
        newProject();

    startTimer (1000);
}

Session::~Session()
{
    stopTimer();
    saveProject();
    closeEdit();
}

//==============================================================================
void Session::loadSettings()
{
    auto v = juce::JSON::parse (getAppDataFolder().getChildFile ("ajustes.json").loadFileAsString());

    if (v.isObject())
    {
        const int lat = (int) v.getProperty ("latency", 128);
        latencyMode = lat <= 64 ? LatencyMode::low : lat >= 256 ? LatencyMode::safe : LatencyMode::normal;
    }

    AudioSetup::apply (engine, latencyMode);
}

void Session::saveSettings()
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("latency", (int) latencyMode);
    getAppDataFolder().createDirectory();
    getAppDataFolder().getChildFile ("ajustes.json").replaceWithText (juce::JSON::toString (juce::var (o)));
}

void Session::setLatency (LatencyMode m)
{
    latencyMode = m;
    AudioSetup::apply (engine, m);
    saveSettings();

    if (edit != nullptr)
        edit->restartPlayback();
}

double Session::outputLatencySeconds() const
{
    if (auto* dev = engine.getDeviceManager().deviceManager.getCurrentAudioDevice())
        if (dev->getCurrentSampleRate() > 0.0)
            return (double) dev->getOutputLatencyInSamples() / dev->getCurrentSampleRate();

    return 0.0;
}

//==============================================================================
// Proyectos
//==============================================================================
juce::Array<juce::File> Session::listProjects() const
{
    juce::Array<juce::File> out;

    for (auto& dir : getProjectsFolder().findChildFiles (juce::File::findDirectories, false))
    {
        auto f = dir.getChildFile (dir.getFileName() + ".tracktionedit");

        if (f.existsAsFile())
            out.add (f);
    }

    struct ByDate
    {
        static int compareElements (const juce::File& a, const juce::File& b)
        {
            return (int) (b.getLastModificationTime().toMilliseconds() - a.getLastModificationTime().toMilliseconds());
        }
    };

    ByDate cmp;
    out.sort (cmp);
    return out;
}

void Session::closeEdit()
{
    if (edit != nullptr)
    {
        edit->getTransport().stop (true, true);
        keyboards.attachEdit (nullptr);
        edit.reset();
    }

    recording = false;
    capture.stop();
}

void Session::setupEdit()
{
    edit->editFileRetriever = [f = projectFile] { return f; };
    edit->playInStopEnabled = true;
    edit->clickTrackEmphasiseBars = true;
    edit->clickTrackRecordingOnly = false;
    edit->getLaunchQuantisation().type = te::LaunchQType::bar;
    edit->getSceneList().ensureNumberOfScenes (numScenes);

    for (auto* t : te::getAudioTracks (*edit))
        t->getClipSlotList().ensureNumberOfSlots (numScenes);

    ensureMasterLimiter();
    edit->getTransport().ensureContextAllocated();
    keyboards.attachEdit (edit.get());
    armAudioInputs();
    getAppDataFolder().createDirectory();
    getAppDataFolder().getChildFile ("ultimo-proyecto.txt").replaceWithText (projectFile.getFullPathName());
    dirty = false;

    if (onEditReplaced)
        onEditReplaced();
}

void Session::ensureMasterLimiter()
{
    // Limitador suave en el master: si varios instrumentos suenan fuerte juntos, no satura.
    auto& list = edit->getMasterPluginList();

    for (auto* p : list)
        if (p->getPluginType() == LimiterPlugin::xmlTypeName)
            return;

    if (auto plugin = edit->getPluginCache().createNewPlugin (LimiterPlugin::xmlTypeName, {}))
        list.insertPlugin (plugin, 0, nullptr);
}

te::LevelMeterPlugin* Session::getMasterMeter()
{
    if (edit == nullptr)
        return nullptr;

    auto& list = edit->getMasterPluginList();

    for (auto* p : list)
        if (auto* m = dynamic_cast<te::LevelMeterPlugin*> (p))
            return m;

    if (auto plugin = edit->getPluginCache().createNewPlugin (te::LevelMeterPlugin::xmlTypeName, {}))
    {
        list.insertPlugin (plugin, -1, nullptr);
        return dynamic_cast<te::LevelMeterPlugin*> (plugin.get());
    }

    return nullptr;
}

void Session::newProject()
{
    closeEdit();

    const auto name = "Proyecto " + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H.%M.%S");
    auto dir = getProjectsFolder().getChildFile (name);
    dir.createDirectory();
    projectFile = dir.getChildFile (name + ".tracktionedit");

    edit = te::createEmptyEdit (engine, projectFile);

    // Tracktion crea una pista vacía de entrada: no la queremos, las pistas las arma Zapada
    for (int i = te::getAudioTracks (*edit).size(); --i >= 0;)
        edit->deleteTrack (te::getAudioTracks (*edit)[i]);

    if (auto* t = edit->tempoSequence.getTempo (0))
        t->setBpm (100.0);

    edit->clickTrackEnabled = false;
    setupEdit();
    saveProject();
}

bool Session::openProject (const juce::File& f)
{
    if (! f.existsAsFile())
        return false;

    closeEdit();
    projectFile = f;
    edit = te::loadEditFromFile (engine, f);

    if (edit == nullptr)
    {
        if (onMessage)
            onMessage ("No se pudo abrir el proyecto " + f.getFileName());

        newProject();
        return false;
    }

    setupEdit();
    return true;
}

bool Session::saveProject()
{
    if (edit == nullptr)
        return false;

    projectFile.getParentDirectory().createDirectory();
    te::EditFileOperations (*edit).save (true, true, false);
    dirty = false;
    return true;
}

bool Session::saveProjectAs (const juce::String& newName)
{
    if (edit == nullptr)
        return false;

    auto name = juce::File::createLegalFileName (newName.trim());

    if (name.isEmpty())
        return false;

    auto dir = getProjectsFolder().getChildFile (name);
    dir.createDirectory();
    const auto target = dir.getChildFile (name + ".tracktionedit");

    if (target == projectFile)
        return saveProject();

    // Se guarda una copia y se sigue trabajando en ella (los audios grabados se copian al guardar).
    projectFile = target;
    edit->editFileRetriever = [f = projectFile] { return f; };
    te::EditFileOperations (*edit).save (true, true, false);
    const bool ok = true;
    getAppDataFolder().getChildFile ("ultimo-proyecto.txt").replaceWithText (projectFile.getFullPathName());

    if (onTracksChanged)
        onTracksChanged();

    return ok;
}

bool Session::exportWav (const juce::File& destination, int bitDepth, juce::String& error)
{
    double end = 0.0;

    for (auto* t : getTracks())
        for (auto* c : t->getClips())
            end = std::max (end, c->getPosition().getEnd().inSeconds());

    if (end <= 0.0)
    {
        error = u8"No hay nada en la línea de tiempo para exportar. En modo Loop usá «Pasar a canción» primero."_s;
        return false;
    }

    stop();

    // el metrónomo no va en el audio exportado
    const bool clickWasOn = edit->clickTrackEnabled.get();
    edit->clickTrackEnabled = false;

    te::Renderer::Parameters p (*edit);
    p.destFile = destination;
    p.audioFormat = engine.getAudioFileFormatManager().getWavFormat();
    p.bitDepth = bitDepth;
    p.blockSizeForAudio = 512;
    p.sampleRateForAudio = 48000.0;
    p.time = tracktion::TimeRange (toTime (0.0), toTime (end));
    p.endAllowance = tracktion::TimeDuration::fromSeconds (3.0);   // cola de reverbs y ecos
    p.canRenderInMono = false;

    for (int i = 0; i < te::getAllTracks (*edit).size(); ++i)
        p.tracksToDo.setBit (i);

    destination.getParentDirectory().createDirectory();
    destination.deleteFile();
    const auto result = te::Renderer::renderToFile ("Exportando", p);

    edit->clickTrackEnabled = clickWasOn;

    // el render libera el motor de reproducción: se vuelve a armar para seguir tocando
    edit->getTransport().ensureContextAllocated();
    armAudioInputs();

    if (! result.existsAsFile())
    {
        error = "No se pudo escribir " + destination.getFileName();
        return false;
    }

    return true;
}

void Session::timerCallback()
{
    if (edit == nullptr)
        return;

    // la grabación terminó por otro lado (por ejemplo, se llegó al final)
    if (recording && ! edit->getTransport().isRecording() && ! edit->getTransport().isPlaying())
        finishRecording();

    if (++autosaveCounter >= 30)
    {
        autosaveCounter = 0;

        if (! recording && dirty)
            saveProject();
    }
}

//==============================================================================
// Transporte
//==============================================================================
bool Session::isPlaying() const
{
    return edit != nullptr && edit->getTransport().isPlaying();
}

double Session::getPositionSeconds() const
{
    return edit != nullptr ? edit->getTransport().getPosition().inSeconds() : 0.0;
}

void Session::setPositionSeconds (double s)
{
    if (edit != nullptr)
        edit->getTransport().setPosition (toTime (std::max (0.0, s)));
}

void Session::play()
{
    if (edit == nullptr || recording)
        return;

    edit->getTransport().play (false);

    if (onTransportChanged)
        onTransportChanged();
}

void Session::stop()
{
    if (edit == nullptr)
        return;

    if (recording)
        finishRecording();
    else
        edit->getTransport().stop (false, false);

    if (onTransportChanged)
        onTransportChanged();
}

void Session::rewind()
{
    if (edit == nullptr)
        return;

    edit->getTransport().setPosition (toTime (0.0));
}

void Session::toggleRecord()
{
    if (recording)
        stop();
    else
        startRecording();
}

void Session::startRecording()
{
    if (edit == nullptr || recording)
        return;

    armAudioInputs();

    if (isCountInOn())
        edit->clickTrackEnabled = true;

    recordStartSeconds = getPositionSeconds();
    capture.start();
    recording = true;

    edit->getTransport().record (false, true);

    if (onTransportChanged)
        onTransportChanged();
}

void Session::finishRecording()
{
    if (! recording || edit == nullptr)
        return;

    recording = false;
    const double endPos = getPositionSeconds();
    capture.stop();
    edit->getTransport().stop (false, false);      // cierra los audios grabados y los deja como clips

    auto events = capture.takeEvents();
    double last = recordStartSeconds;

    for (auto& ev : events)
        last = std::max (last, ev.editSeconds);

    const double from = quantiseBarFloor (recordStartSeconds);
    double to = quantiseBarCeil (std::max (endPos, last + 0.05));

    if (to <= from)
        to = from + getBarSeconds();

    for (auto* t : getTracks())
    {
        if (! isMidiTrack (*t) || ! isArmed (*t))
            continue;

        auto notes = MidiCapture::buildNotes (events, t->itemID, recordStartSeconds, to);

        if (notes.empty())
            continue;

        if (auto clip = te::insertMIDIClip (*t, "Toma " + juce::String (takeCounter++),
                                            tracktion::TimeRange (toTime (from), toTime (to))))
            MidiCapture::fillClip (*clip, notes, from, recordQuantise);
    }

    markDirty();

    if (onTracksChanged)
        onTracksChanged();

    if (onTransportChanged)
        onTransportChanged();
}

double Session::getTempo() const
{
    return edit != nullptr ? edit->tempoSequence.getBpmAt (toTime (0.0)) : 100.0;
}

void Session::setTempo (double bpm)
{
    if (edit == nullptr)
        return;

    if (auto* t = edit->tempoSequence.getTempo (0))
        t->setBpm (juce::jlimit (30.0, 300.0, bpm));

    markDirty();
}

bool Session::isMetronomeOn() const    { return edit != nullptr && edit->clickTrackEnabled.get(); }
void Session::setMetronome (bool on)   { if (edit != nullptr) edit->clickTrackEnabled = on; }
bool Session::isCountInOn() const      { return edit != nullptr && edit->getCountInMode() != te::Edit::CountIn::none; }

void Session::setCountIn (bool on)
{
    if (edit != nullptr)
        edit->setCountInMode (on ? te::Edit::CountIn::oneBar : te::Edit::CountIn::none);
}

bool Session::isLooping() const        { return edit != nullptr && edit->getTransport().looping.get(); }
void Session::setLooping (bool on)     { if (edit != nullptr) edit->getTransport().looping = on; }

void Session::setLoopRangeSeconds (double s, double e)
{
    if (edit != nullptr)
        edit->getTransport().setLoopRange (tracktion::TimeRange (toTime (s), toTime (e)));
}

double Session::getBarSeconds() const
{
    return 240.0 / std::max (30.0, getTempo());     // compás de 4/4
}

double Session::quantiseBarFloor (double s) const
{
    const double bar = getBarSeconds();
    return std::floor (std::max (0.0, s) / bar + 1.0e-6) * bar;
}

double Session::quantiseBarCeil (double s) const
{
    const double bar = getBarSeconds();
    return std::ceil (std::max (0.0, s) / bar - 1.0e-6) * bar;
}

//==============================================================================
// Pistas
//==============================================================================
std::vector<te::AudioTrack*> Session::getTracks() const
{
    std::vector<te::AudioTrack*> out;

    if (edit != nullptr)
        for (auto* t : te::getAudioTracks (*edit))
            if (t->state[tags::kind].toString() != "bus" && kindOf (*t) != TrackKind::other)
                out.push_back (t);

    return out;
}

te::AudioTrack* Session::findTrack (te::EditItemID id) const
{
    if (edit != nullptr)
        for (auto* t : te::getAudioTracks (*edit))
            if (t->itemID == id)
                return t;

    return nullptr;
}

te::AudioTrack* Session::createTrackSlot (const juce::String& name)
{
    const int n = te::getAudioTracks (*edit).size();
    edit->ensureNumberOfAudioTracks (n + 1);

    auto* t = te::getAudioTracks (*edit)[n];

    if (t != nullptr)
    {
        t->setName (name);
        t->getClipSlotList().ensureNumberOfSlots (numScenes);
    }

    return t;
}

te::AudioTrack* Session::addAudioTrack (int inputIndex)
{
    auto* t = createTrackSlot (inputIndex == 0 ? u8"Micrófono"_s : "Guitarra / instrumento");

    if (t == nullptr)
        return nullptr;

    t->state.setProperty (tags::kind, "audio", nullptr);
    t->state.setProperty (tags::input, inputIndex, nullptr);
    t->state.setProperty (armedProp, true, nullptr);
    t->setColour (trackColour (6 + inputIndex));

    armAudioInputs();
    edit->restartPlayback();
    markDirty();

    if (onTracksChanged)
        onTracksChanged();

    return t;
}

te::AudioTrack* Session::addInstrumentTrack (const juce::String& instrumentId)
{
    const auto* info = instruments.find (instrumentId);
    auto* t = createTrackSlot (info != nullptr ? info->label : "Instrumento");

    if (t == nullptr)
        return nullptr;

    t->state.setProperty (tags::kind, "instrument", nullptr);
    t->state.setProperty (tags::instrument, instrumentId, nullptr);
    t->state.setProperty (armedProp, true, nullptr);
    t->setColour (trackColour (te::getAudioTracks (*edit).size()));

    instruments.loadInto (*t, instrumentId);
    edit->restartPlayback();
    markDirty();

    if (onTracksChanged)
        onTracksChanged();

    return t;
}

void Session::removeTrack (te::AudioTrack& t)
{
    if (kindOf (t) == TrackKind::keyboard)
        return;

    keyboards.releaseTrack (t.itemID);
    edit->deleteTrack (&t);
    edit->restartPlayback();
    markDirty();

    if (onTracksChanged)
        onTracksChanged();
}

void Session::renameTrack (te::AudioTrack& t, const juce::String& name)
{
    t.setName (name);
    markDirty();
}

juce::String Session::getTrackInstrumentId (te::AudioTrack& t) const
{
    switch (kindOf (t))
    {
        case TrackKind::keyboard:
            if (auto* rec = const_cast<KeyboardManager&> (keyboards).getRecord (t.state[tags::keyboard].toString()))
                return rec->instrumentId.isEmpty() ? "piano" : rec->instrumentId;
            return "piano";

        case TrackKind::drums:
            if (auto* rec = const_cast<KeyboardManager&> (keyboards).getRecord (t.state[tags::drums].toString()))
                return rec->drumKitId;
            return "drums";

        case TrackKind::instrument:
            return t.state[tags::instrument].toString();

        default:
            return {};
    }
}

juce::String Session::getTrackInstrumentLabel (te::AudioTrack& t) const
{
    if (kindOf (t) == TrackKind::audio)
        return t.state[tags::input].toString() == "1" ? "Entrada 2 (guitarra)" : u8"Entrada 1 (micrófono)"_s;

    if (auto* info = instruments.find (getTrackInstrumentId (t)))
        return info->label;

    return "Piano";
}

void Session::setTrackInstrument (te::AudioTrack& t, const juce::String& id)
{
    const auto kind = kindOf (t);

    if (kind == TrackKind::keyboard)
    {
        const auto rid = t.state[tags::keyboard].toString();
        bool connectedHere = false;

        for (auto& k : keyboards.getConnected())
            if (k.recordId == rid && (k.activeTrackId == t.itemID || ! k.activeTrackId.isValid()))
                connectedHere = true;

        if (connectedHere)
        {
            keyboards.setInstrument (rid, id);
        }
        else
        {
            if (auto* rec = keyboards.getMutableRecord (rid))
                rec->instrumentId = id;

            keyboards.saveRegistry();
            instruments.loadInto (t, id);
        }
    }
    else if (kind == TrackKind::drums)
    {
        const auto rid = t.state[tags::drums].toString();

        if (keyboards.getRecord (rid) != nullptr)
            keyboards.setDrumKit (rid, id);
        else
            instruments.loadInto (t, id);
    }
    else if (kind == TrackKind::instrument)
    {
        t.state.setProperty (tags::instrument, id, nullptr);

        if (auto* k = keyboards.findKeyboardFor (t.itemID); k != nullptr && k->drumTrackId != t.itemID)
            keyboards.setInstrument (k->recordId, id);
        else
            instruments.loadInto (t, id);
    }

    markDirty();

    if (onTracksChanged)
        onTracksChanged();
}

bool Session::isArmed (te::AudioTrack& t) const
{
    if (t.state.hasProperty (armedProp))
        return (bool) t.state[armedProp];

    return kindOf (t) != TrackKind::audio;
}

void Session::setArmed (te::AudioTrack& t, bool on)
{
    t.state.setProperty (armedProp, on, nullptr);

    if (kindOf (t) == TrackKind::audio)
        armAudioInputs();

    if (onTracksChanged)
        onTracksChanged();
}

bool Session::hasAudioInput() const
{
    return engine.getDeviceManager().getNumWaveInDevices() > 0;
}

void Session::armAudioInputs()
{
    if (edit == nullptr)
        return;

    auto devices = engine.getDeviceManager().getWaveInputDevices();

    for (auto* d : devices)
    {
        d->setStereoPair (false);
        d->setEnabled (true);
    }

    edit->getTransport().ensureContextAllocated();

    for (auto* inst : edit->getAllInputDevices())
    {
        auto* wave = dynamic_cast<te::WaveInputDevice*> (&inst->getInputDevice());

        if (wave == nullptr)
            continue;

        const int index = (int) (std::find (devices.begin(), devices.end(), wave) - devices.begin());

        for (auto* t : te::getAudioTracks (*edit))
        {
            if (kindOf (*t) != TrackKind::audio || (int) t->state[tags::input] != index)
                continue;

            [[maybe_unused]] auto r = inst->setTarget (t->itemID, true, &edit->getUndoManager(), 0);
            inst->setRecordingEnabled (t->itemID, isArmed (*t));
        }
    }
}

bool Session::isMonitoring (te::AudioTrack& t) const
{
    return (bool) t.state["zapadaMonitor"];
}

void Session::setMonitoring (te::AudioTrack& t, bool on)
{
    t.state.setProperty ("zapadaMonitor", on, nullptr);
    auto devices = engine.getDeviceManager().getWaveInputDevices();
    const int index = (int) t.state[tags::input];

    if (index >= 0 && index < (int) devices.size())
        devices[(size_t) index]->setMonitorMode (on ? te::InputDevice::MonitorMode::on
                                                    : te::InputDevice::MonitorMode::off);

    if (onTracksChanged)
        onTracksChanged();
}

void Session::routeKeyboardTo (const juce::String& recordId, te::AudioTrack& t)
{
    if (! isMidiTrack (t) || kindOf (t) == TrackKind::drums)
        return;

    keyboards.setActiveTrack (recordId, &t);
}

//==============================================================================
// Mezcla
//==============================================================================
float Session::getVolume (te::AudioTrack& t) const
{
    auto* v = t.getVolumePlugin();
    return v != nullptr ? v->getSliderPos() : 0.8f;
}

void Session::setVolume (te::AudioTrack& t, float pos)
{
    if (auto* v = t.getVolumePlugin())
        v->setSliderPos (juce::jlimit (0.0f, 1.0f, pos));

    markDirty();
}

float Session::getPan (te::AudioTrack& t) const
{
    auto* v = t.getVolumePlugin();
    return v != nullptr ? v->getPan() : 0.0f;
}

void Session::setPan (te::AudioTrack& t, float pan)
{
    if (auto* v = t.getVolumePlugin())
        v->setPan (juce::jlimit (-1.0f, 1.0f, pan));

    markDirty();
}

float Session::getMasterVolume() const
{
    if (edit != nullptr)
        if (auto v = edit->getMasterVolumePlugin())
            return v->getSliderPos();

    return 0.8f;
}

void Session::setMasterVolume (float pos)
{
    if (edit != nullptr)
        if (auto v = edit->getMasterVolumePlugin())
            v->setSliderPos (juce::jlimit (0.0f, 1.0f, pos));

    markDirty();
}

te::Plugin* Session::findSendPlugin (te::AudioTrack& t, int bus) const
{
    for (auto* p : t.pluginList)
        if (auto* send = dynamic_cast<te::AuxSendPlugin*> (p))
            if (send->getBusNumber() == bus)
                return send;

    return nullptr;
}

te::AudioTrack* Session::getBusTrack (int bus)
{
    for (auto* t : te::getAudioTracks (*edit))
        if (t->state[tags::kind].toString() == "bus" && (int) t->state[busProp] == bus)
            return t;

    auto* t = createTrackSlot (bus == busReverb ? "Reverb" : "Eco");

    if (t == nullptr)
        return nullptr;

    t->state.setProperty (tags::kind, "bus", nullptr);
    t->state.setProperty (busProp, bus, nullptr);

    auto& cache = edit->getPluginCache();

    if (auto ret = cache.createNewPlugin (te::AuxReturnPlugin::xmlTypeName, {}))
    {
        if (auto* r = dynamic_cast<te::AuxReturnPlugin*> (ret.get()))
            r->busNumber = bus;

        t->pluginList.insertPlugin (ret, 0, nullptr);
    }

    if (bus == busReverb)
    {
        if (auto fx = cache.createNewPlugin (te::ReverbPlugin::xmlTypeName, {}))
        {
            if (auto* r = dynamic_cast<te::ReverbPlugin*> (fx.get()))
            {
                r->dryParam->setParameter (0.0f, juce::sendNotification);
                r->wetParam->setParameter (1.0f, juce::sendNotification);
                r->roomSizeParam->setParameter (0.75f, juce::sendNotification);
            }

            t->pluginList.insertPlugin (fx, 1, nullptr);
        }
    }
    else
    {
        if (auto fx = cache.createNewPlugin (te::DelayPlugin::xmlTypeName, {}))
        {
            if (auto* d = dynamic_cast<te::DelayPlugin*> (fx.get()))
            {
                d->mixProportion->setParameter (1.0f, juce::sendNotification);
                d->lengthMs = 375;
            }

            t->pluginList.insertPlugin (fx, 1, nullptr);
        }
    }

    edit->restartPlayback();
    return t;
}

float Session::getSend (te::AudioTrack& t, int bus) const
{
    if (auto* p = findSendPlugin (t, bus))
        if (auto* send = dynamic_cast<te::AuxSendPlugin*> (p))
            if (! send->isMute())
                return juce::jlimit (0.0f, 1.0f, (send->getGainDb() + 40.0f) / 40.0f);

    return 0.0f;
}

void Session::setSend (te::AudioTrack& t, int bus, float level)
{
    level = juce::jlimit (0.0f, 1.0f, level);
    getBusTrack (bus);

    auto* existing = findSendPlugin (t, bus);

    if (existing == nullptr)
    {
        if (level <= 0.001f)
            return;

        if (auto p = edit->getPluginCache().createNewPlugin (te::AuxSendPlugin::xmlTypeName, {}))
        {
            if (auto* s = dynamic_cast<te::AuxSendPlugin*> (p.get()))
                s->busNumber = bus;

            t.pluginList.insertPlugin (p, -1, nullptr);
            existing = p.get();
            edit->restartPlayback();
        }
    }

    if (auto* send = dynamic_cast<te::AuxSendPlugin*> (existing))
    {
        send->setMute (level <= 0.001f);
        send->setGainDb (-40.0f + 40.0f * level);
    }

    markDirty();
}

te::Plugin* Session::addInsert (te::AudioTrack& t, const juce::String& effectId)
{
    const auto* info = findEffect (effectId);

    if (info == nullptr || (int) getInserts (t).size() >= maxInserts)
        return nullptr;

    auto plugin = edit->getPluginCache().createNewPlugin (info->xmlType, {});

    if (plugin == nullptr)
        return nullptr;

    int index = t.pluginList.size();

    if (auto* vol = t.getVolumePlugin())
        index = t.pluginList.indexOf (vol);

    t.pluginList.insertPlugin (plugin, index, nullptr);
    edit->restartPlayback();
    markDirty();
    return plugin.get();
}

void Session::removeInsert (te::AudioTrack&, te::Plugin& p)
{
    p.deleteFromParent();
    edit->restartPlayback();
    markDirty();
}

//==============================================================================
void Session::handleKnob (const juce::String& recordId, int knob, float value)
{
    for (auto& k : keyboards.getConnected())
    {
        if (k.recordId != recordId)
            continue;

        if (auto* t = keyboards.getActiveTrack (k))
        {
            if (knob == 0)       setVolume (*t, value);
            else if (knob == 1)  setPan (*t, value * 2.0f - 1.0f);
            else if (knob == 2)  setSend (*t, busReverb, value);
            else if (knob == 3)  setSend (*t, busDelay, value);
        }
    }
}
} // namespace zapada
