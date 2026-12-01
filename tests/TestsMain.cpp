#include "engine/AudioSetup.h"
#include "engine/KeyboardRegistry.h"
#include "plugins/SfizzPlugin.h"
#include "plugins/Sf2Plugin.h"
#include "plugins/LimiterPlugin.h"
#include "plugins/CustomEffects.h"
#include "engine/BuiltInInstruments.h"
#include "engine/Session.h"
#include "engine/ZapadaEngine.h"
#include "engine/MidiCapture.h"
#include "engine/LoopController.h"
#include <cstdio>

using namespace zapada;

static int failures = 0;

#define CHECK(cond) \
    do { if (! (cond)) { std::printf ("FALLA  %s:%d  %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (false)

static void testKeyboardMatching()
{
    KeyboardRegistry reg;
    std::set<juce::String> inUse;

    // teclado nuevo
    auto a = reg.resolve ("id-A", "MPK mini 3", inUse);
    CHECK (a.isNew);
    reg.setInstrument (a.record->id, "bass");
    inUse.insert (a.record->id);

    // un segundo teclado del mismo modelo es otro registro distinto
    auto b = reg.resolve ("id-B", "MPK mini 3", inUse);
    CHECK (b.isNew);
    CHECK (b.record != a.record);
    inUse.insert (b.record->id);

    // se desenchufan los dos; vuelve el A por otro puerto USB (otro identifier)
    inUse.clear();
    auto a2 = reg.resolve ("id-A-otro-puerto", "MPK mini 3", inUse);
    CHECK (! a2.isNew);
    CHECK (a2.record->id == a.record->id);           // el primero que no estaba en uso
    CHECK (a2.record->instrumentId == "bass");        // se acuerda del instrumento

    // el identifier exacto gana al nombre
    inUse.clear();
    auto b2 = reg.resolve ("id-B", "MPK mini 3", inUse);
    CHECK (b2.record->id == b.record->id);

    // un teclado con otro nombre es nuevo
    auto c = reg.resolve ("id-C", "Casio CTK", inUse);
    CHECK (c.isNew);
}

static void testRegistryPersistence()
{
    KeyboardRegistry reg;
    std::set<juce::String> none;
    auto a = reg.resolve ("id-A", "Teclado 1", none);
    reg.setInstrument (a.record->id, "epiano");

    KeyboardRegistry loaded;
    CHECK (loaded.fromJson (reg.toJson()));
    CHECK (loaded.size() == 1);

    auto again = loaded.resolve ("id-A", "Teclado 1", none);
    CHECK (! again.isNew);
    CHECK (again.record->instrumentId == "epiano");
}

static void testPreferredDevice()
{
    CHECK (AudioSetup::findPreferredDevice ({ "Altavoces", "Microphone", "UMC22 Audio" }) == 2);
    CHECK (AudioSetup::findPreferredDevice ({ "Altavoces", "USB Audio CODEC " }) == 1);
    CHECK (AudioSetup::findPreferredDevice ({ "Altavoces", "Realtek" }) == -1);
}

static void testSfizzRender (const juce::File& sfz)
{
    // Prueba de render sin pantalla: carga un SFZ, toca una nota y exige que no sea silencio.
    if (! sfz.existsAsFile())
    {
        std::printf ("(se omite el test de sfizz: no hay %s)\n", sfz.getFullPathName().toRawUTF8());
        return;
    }

    te::Engine engine ("ZapadaTests");
    engine.getPluginManager().createBuiltInType<SfizzPlugin>();
    auto edit = te::createEmptyEdit (engine, juce::File::createTempFile (".tracktionedit"));
    auto plugin = edit->getPluginCache().createNewPlugin (SfizzPlugin::xmlTypeName, {});
    auto* sfizz = dynamic_cast<SfizzPlugin*> (plugin.get());
    CHECK (sfizz != nullptr);

    if (sfizz == nullptr)
        return;

    CHECK (sfizz->loadSfz (sfz));
    sfizz->initialise ({ tracktion::TimePosition(), 48000.0, 512 });

    te::MidiMessageArray midi;
    midi.addMidiMessage (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0.0, te::MPESourceID());

    juce::AudioBuffer<float> buffer (2, 512);
    float peak = 0.0f;

    for (int block = 0; block < 20; ++block)
    {
        buffer.clear();
        te::PluginRenderContext ctx (&buffer, 0, 512, block == 0 ? &midi : nullptr, 0.0,
                                     tracktion::TimeRange(), true, false, true, false);
        sfizz->applyToBuffer (ctx);
        peak = juce::jmax (peak, buffer.getMagnitude (0, 512));
    }

    CHECK (peak > 0.001f);
}


// Toca una nota con el banco GM y devuelve lo que sonó (para comparar instrumentos).
static juce::AudioBuffer<float> renderSf2Note (te::Engine& engine, const juce::File& sf2, int bank, int program, int note, bool& ok, bool chord = false)
{
    auto edit = te::createEmptyEdit (engine, juce::File::createTempFile (".tracktionedit"));
    auto plugin = edit->getPluginCache().createNewPlugin (Sf2Plugin::xmlTypeName, {});
    auto* p = dynamic_cast<Sf2Plugin*> (plugin.get());
    ok = p != nullptr && p->setSound (sf2, bank, program);

    juce::AudioBuffer<float> out (2, 48000);
    out.clear();

    if (! ok)
        return out;

    p->initialise ({ tracktion::TimePosition(), 48000.0, 512 });

    te::MidiMessageArray midi;
    midi.addMidiMessage (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 0.0, te::MPESourceID());

    if (chord)
    {
        midi.addMidiMessage (juce::MidiMessage::noteOn (1, note + 4, (juce::uint8) 100), 0.0, te::MPESourceID());
        midi.addMidiMessage (juce::MidiMessage::noteOn (1, note + 7, (juce::uint8) 100), 0.0, te::MPESourceID());
    }

    juce::AudioBuffer<float> block (2, 512);

    for (int b = 0; b < 48000 / 512; ++b)
    {
        block.clear();
        te::PluginRenderContext ctx (&block, 0, 512, b == 0 ? &midi : nullptr, 0.0,
                                     tracktion::TimeRange(), true, false, true, false);
        p->applyToBuffer (ctx);

        for (int ch = 0; ch < 2; ++ch)
            out.copyFrom (ch, b * 512, block, ch, 0, 512);
    }

    return out;
}

// Al arrancar, el administrador de audio de Windows avisa un cambio de dispositivo a los ~3 s y Tracktion frena el
// transporte una vez. Las pruebas en tiempo real esperan a que pase.
static void waitForAudioToSettle()
{
    juce::MessageManager::getInstance()->runDispatchLoopUntil (3800);
}

static void testSf2Instruments()
{
    const juce::File sf2 (ZAPADA_SF2_PATH);

    if (! sf2.existsAsFile())
    {
        std::printf ("(se omite el test de SF2: no hay %s)\n", sf2.getFullPathName().toRawUTF8());
        return;
    }

    te::Engine engine ("ZapadaTests");
    engine.getPluginManager().createBuiltInType<Sf2Plugin>();

    bool ok1 = false, ok2 = false, ok3 = false;
    auto piano = renderSf2Note (engine, sf2, 0, 0, 60, ok1);     // piano de cola
    auto violin = renderSf2Note (engine, sf2, 0, 40, 60, ok2);   // violín
    auto kick = renderSf2Note (engine, sf2, 128, 0, 36, ok3);    // bombo de la batería

    std::puts (("niveles: piano " + juce::String (piano.getMagnitude (0, 0, 48000), 3) + ", violin "
                + juce::String (violin.getMagnitude (0, 0, 48000), 3) + ", bombo "
                + juce::String (kick.getMagnitude (0, 0, 48000), 3)).toRawUTF8());
    {
        bool okc = false;
        auto chord = renderSf2Note (engine, sf2, 0, 0, 60, okc, true);
        std::puts (("acorde de piano: " + juce::String (chord.getMagnitude (0, 0, 48000), 4)).toRawUTF8());
    }

    CHECK (ok1 && ok2 && ok3);
    CHECK (piano.getMagnitude (0, 0, 48000) > 0.01f);
    CHECK (violin.getMagnitude (0, 0, 48000) > 0.01f);
    CHECK (kick.getMagnitude (0, 0, 48000) > 0.01f);

    // el piano y el violín tienen que sonar distinto: la diferencia no puede ser casi cero
    juce::AudioBuffer<float> diff (1, 48000);
    diff.copyFrom (0, 0, piano, 0, 0, 48000);
    diff.addFrom (0, 0, violin, 0, 0, 48000, -1.0f);
    CHECK (diff.getRMSLevel (0, 0, 48000) > 0.3f * piano.getRMSLevel (0, 0, 48000));

    // el catálogo trae los 128 GM, las baterías y los 6 favoritos de siempre
    BuiltInInstruments lib (engine);
    CHECK (lib.getAll().size() >= 6 + 128 + 10);
    CHECK (lib.find ("gm:127") != nullptr);
    CHECK (lib.find ("kit:8") != nullptr);
    CHECK (lib.find ("epiano")->gmProgram == 4);
}

static float peakOf (const juce::File& wav, double& seconds)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (wav));

    if (r == nullptr)
        return -1.0f;

    seconds = (double) r->lengthInSamples / r->sampleRate;
    juce::AudioBuffer<float> b ((int) r->numChannels, (int) juce::jmin ((juce::int64) 48000 * 30, r->lengthInSamples));
    r->read (&b, 0, b.getNumSamples(), 0, true, true);
    return b.getMagnitude (0, b.getNumSamples());
}

// Proyecto completo sin pantalla: pista de instrumento + notas + efecto + envío + exportación a WAV.
static void testSessionExport()
{
    auto root = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("zapada-test-root");
    root.deleteRecursively();
    Session::setRootFolderForTests (root);

    ZapadaUIBehaviour* ui = nullptr;
    auto enginePtr = createEngine (&ui);
    ui->onWarning = [] (const juce::String& m) { std::printf ("aviso del motor: %s\n", m.toRawUTF8()); };
    auto& engine = *enginePtr;
    Session session (engine);

    std::printf ("pistas al abrir (teclados conectados): %d\n", (int) session.getTracks().size());
    CHECK (session.getEdit().getTransport().getPosition().inSeconds() == 0.0);
    CHECK (session.getTracks().empty() || session.getKeyboards().getConnected().size() > 0);   // sin teclados, un proyecto nuevo no tiene pistas
    CHECK (session.getTempo() == 100.0);

    auto* piano = session.addInstrumentTrack ("gm:0");
    auto* bass  = session.addInstrumentTrack ("bass");
    auto* kit   = session.addInstrumentTrack ("drums");
    CHECK (piano != nullptr && bass != nullptr && kit != nullptr);
    auto countInstrumentTracks = [&]
    {
        int n = 0;
        for (auto* t : session.getTracks())
            if (kindOf (*t) == TrackKind::instrument)
                ++n;
        return n;
    };

    CHECK (countInstrumentTracks() == 3);

    if (piano == nullptr || bass == nullptr || kit == nullptr)
        return;

    // dos compases de 4/4 a 100 bpm = 4,8 s
    const double bar = session.getBarSeconds();
    CHECK (std::abs (bar - 2.4) < 1.0e-9);

    auto makeClip = [&] (te::AudioTrack& t, std::vector<MidiCapture::Note> notes)
    {
        auto clip = te::insertMIDIClip (t, "test", tracktion::TimeRange (session.toTime (0.0), session.toTime (bar * 2)));
        CHECK (clip != nullptr);
        MidiCapture::fillClip (*clip, notes, 0.0, 0.0);
        CHECK (clip->getSequence().getNumNotes() == (int) notes.size());
    };

    makeClip (*piano, { { 60, 100, 0.0, 1.0 }, { 64, 100, 0.0, 1.0 }, { 67, 100, 0.0, 1.0 }, { 72, 90, 2.4, 3.4 } });
    makeClip (*bass,  { { 36, 110, 0.0, 0.6 }, { 43, 110, 1.2, 1.8 }, { 36, 110, 2.4, 3.0 } });
    makeClip (*kit,   { { 36, 120, 0.0, 0.1 }, { 38, 110, 1.2, 1.3 }, { 42, 80, 0.6, 0.7 }, { 36, 120, 2.4, 2.5 } });

    std::puts (("volumen pista dB " + juce::String (piano->getVolumePlugin()->getVolumeDb())
                + " master dB " + juce::String (session.getEdit().getMasterVolumePlugin()->getVolumeDb())
                + " fader " + juce::String (session.getVolume (*piano))).toRawUTF8());

    for (auto* mp : session.getEdit().getMasterPluginList())
        std::puts (("master: " + mp->getName() + " umbral? " + mp->getPluginType()).toRawUTF8());

    {
        // una sola nota por todo el recorrido del proyecto, para comparar con el plugin directo
        auto* one = session.addInstrumentTrack ("gm:0");
        makeClip (*one, { { 60, 100, 0.0, 1.0 } });

        for (auto* t : { piano, bass, kit })
            t->setMute (true);

        juce::String err;
        auto f = root.getChildFile ("una.wav");
        session.exportWav (f, 24, err);
        double secs = 0.0;
        std::puts (("una nota C4 por el proyecto: pico " + juce::String (peakOf (f, secs), 4) + " (directo 0.208)").toRawUTF8());

        for (auto* t : { piano, bass, kit })
            t->setMute (false);

        session.removeTrack (*one);
    }

    for (auto* solo : { piano, bass, kit })
    {
        for (auto* t : { piano, bass, kit })
            t->setMute (t != solo);

        juce::String err;
        auto f = root.getChildFile ("solo.wav");
        session.exportWav (f, 24, err);
        double secs = 0.0;
        std::puts (("solo " + solo->getName() + ": pico " + juce::String (peakOf (f, secs), 6) + " " + err).toRawUTF8());
    }

    for (auto* t : { piano, bass, kit })
        t->setMute (false);

    {
        // seco: sin efectos ni envíos
        juce::String err;
        auto dry = root.getChildFile ("seco.wav");
        session.exportWav (dry, 16, err);
        double secs = 0.0;
        const float dp = peakOf (dry, secs);
        std::printf ("seco: pico %.3f\n", dp);
        CHECK (dp < 0.999f);
    }

    // efectos y envíos
    CHECK (session.addInsert (*piano, "reverb") != nullptr);
    CHECK (session.addInsert (*piano, "compressor") != nullptr);
    CHECK (getInserts (*piano).size() == 2);
    session.setSend (*piano, busReverb, 0.6f);
    session.setSend (*bass, busDelay, 0.3f);
    CHECK (session.getSend (*piano, busReverb) > 0.5f);
    CHECK (countInstrumentTracks() == 3);     // los buses no cuentan como pistas del usuario

    session.setVolume (*bass, 0.7f);
    session.setPan (*piano, -0.3f);
    CHECK (std::abs (session.getPan (*piano) + 0.3f) < 0.01f);

    auto out = root.getChildFile ("salida.wav");
    juce::String error;
    CHECK (session.exportWav (out, 16, error));

    if (error.isNotEmpty())
        std::printf ("export: %s\n", error.toRawUTF8());

    double seconds = 0.0;
    const float peak = peakOf (out, seconds);
    std::printf ("export: %.2f s, pico %.3f\n", seconds, peak);
    {
        juce::AudioFormatManager fm; fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (out));
        juce::AudioBuffer<float> b (2, (int) r->lengthInSamples);
        r->read (&b, 0, b.getNumSamples(), 0, true, true);
        for (int w = 0; w < 12; ++w)
            std::printf ("  %.1f s: pico %.3f\n", w * 0.5, b.getMagnitude (0, w * 24000, juce::jmin (24000, b.getNumSamples() - w * 24000)));
    }
    CHECK (peak > 0.05f);
    CHECK (peak < 0.999f);
    CHECK (seconds > 4.7);

    // guardar y volver a abrir conserva pistas y notas
    CHECK (session.saveProject());
    const auto file = session.getProjectFile();
    CHECK (session.openProject (file));
    CHECK (countInstrumentTracks() == 3);
    int notes = 0;

    for (auto* t : session.getTracks())
        for (auto* c : t->getClips())
            if (auto* mc = dynamic_cast<te::MidiClip*> (c))
                notes += mc->getSequence().getNumNotes();

    CHECK (notes == 11);
}

// La captura convierte lo tocado en notas (con pedal, notas sueltas y recorte a la ventana).
static void testLimiter()
{
    CHECK (LimiterPlugin::soft (0.5f) == 0.5f);
    CHECK (LimiterPlugin::soft (-0.7f) == -0.7f);
    CHECK (LimiterPlugin::soft (1.5f) < 1.0f && LimiterPlugin::soft (1.5f) > 0.9f);
    CHECK (LimiterPlugin::soft (-8.0f) >= -1.0f);
    CHECK (LimiterPlugin::soft (1.0f) > LimiterPlugin::soft (0.9f));     // sigue siendo creciente
}

static void testMidiCapture()
{
    MidiCapture cap;
    cap.start();
    te::EditItemID track = te::EditItemID::fromRawID (7);

    auto on  = [&] (double t, int n) { cap.add (track, juce::MidiMessage::noteOn (1, n, (juce::uint8) 100), t); };
    auto off = [&] (double t, int n) { cap.add (track, juce::MidiMessage::noteOff (1, n), t); };

    on (1.0, 60);  off (1.5, 60);
    on (2.0, 64);  cap.add (track, juce::MidiMessage::controllerEvent (1, 64, 127), 2.1);  off (2.3, 64);
    cap.add (track, juce::MidiMessage::controllerEvent (1, 64, 0), 3.0);                   // el pedal sostiene hasta acá
    on (3.5, 67);                                                                           // queda colgada hasta el final de la ventana
    on (0.2, 50);  off (0.4, 50);                                                           // antes de la ventana: se descarta
    cap.add (track, juce::MidiMessage::noteOn (1, 30, (juce::uint8) 100), std::numeric_limits<double>::quiet_NaN());   // sin posición: se ignora

    auto events = cap.takeEvents();
    auto notes = MidiCapture::buildNotes (events, track, 1.0, 4.0);
    CHECK (notes.size() == 3);

    if (notes.size() == 3)
    {
        CHECK (notes[0].pitch == 60 && std::abs (notes[0].endSeconds - 1.5) < 1.0e-9);
        CHECK (notes[1].pitch == 64 && std::abs (notes[1].endSeconds - 3.0) < 1.0e-9);
        CHECK (notes[2].pitch == 67 && std::abs (notes[2].endSeconds - 4.0) < 1.0e-9);
    }
}

// Modo Loop: celdas, lanzamiento por escena en tiempo real y paso a canción.
static void testLoopMode()
{
    auto root = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("zapada-test-root2");
    root.deleteRecursively();
    Session::setRootFolderForTests (root);

    auto enginePtr = createEngine();
    auto& engine = *enginePtr;
    Session session (engine);
    LoopController loop (session);

    auto* piano = session.addInstrumentTrack ("gm:0");
    auto* kit   = session.addInstrumentTrack ("drums");
    CHECK (piano != nullptr && kit != nullptr);

    if (piano == nullptr || kit == nullptr)
        return;

    // celdas: un acorde de 2 compases en la escena 1 y un ritmo de 1 compás en las escenas 1 y 2
    auto* chord = loop.ensureMidiClip (*piano, 0, 2);
    CHECK (chord != nullptr);
    MidiCapture::fillClip (*chord, { { 60, 100, 0.0, 2.0 }, { 64, 100, 0.0, 2.0 }, { 67, 100, 0.0, 2.0 } }, 0.0, 0.0);

    auto* beat = loop.ensureMidiClip (*kit, 0, 1);
    CHECK (beat != nullptr);
    MidiCapture::fillClip (*beat, { { 36, 120, 0.0, 0.1 }, { 42, 80, 0.6, 0.7 }, { 38, 110, 1.2, 1.3 }, { 42, 80, 1.8, 1.9 } }, 0.0, 0.0);

    loop.copyCell (*kit, 0, 1);
    CHECK (loop.getCell (*kit, 1).clip != nullptr);
    CHECK (loop.getCell (*piano, 1).clip == nullptr);

    // paso a canción: escena 1 (2 compases) x2 + escena 2 (1 compás) x2 = 6 compases
    CHECK (loop.toSong (2) == 6);
    int songClips = 0;

    for (auto* t : session.getTracks())
        songClips += t->getClips().size();

    // piano: 2 copias (acorde); batería: escena 1 (2 compases, ritmo de 1 compás tileado = 2 clips) x2 = 4, escena 2: 2 -> 6
    CHECK (songClips == 8);

    // en tiempo real (solo si hay dispositivo de audio)
    if (engine.getDeviceManager().deviceManager.getCurrentAudioDevice() == nullptr)
    {
        std::puts ("(se omite el lanzamiento en tiempo real: no hay dispositivo de audio)");
        return;
    }

    waitForAudioToSettle();
    session.rewind();
    loop.launchScene (0);
    bool sawPlaying = false;
    const auto t0 = juce::Time::getMillisecondCounter();

    while (juce::Time::getMillisecondCounter() - t0 < 6000 && ! sawPlaying)
    {
        juce::MessageManager::getInstance()->runDispatchLoopUntil (20);

        if ((juce::Time::getMillisecondCounter() - t0) % 1000 < 25)
        {
            auto c = loop.getCell (*piano, 0);
            auto* dev = engine.getDeviceManager().deviceManager.getCurrentAudioDevice();
            std::puts (("  t=" + juce::String ((int) (juce::Time::getMillisecondCounter() - t0)) + " pos " + juce::String (session.getPositionSeconds(), 2)
                        + " reproduciendo " + juce::String ((int) session.isPlaying()) + " en cola " + juce::String ((int) c.queued)
                        + " suena " + juce::String ((int) c.playing) + " dispositivo " + (dev != nullptr ? dev->getName() : juce::String ("-"))
                        + " abierto " + juce::String ((int) (dev != nullptr && dev->isPlaying()))).toRawUTF8());
        }

        sawPlaying = loop.getCell (*piano, 0).playing && loop.getCell (*kit, 0).playing;
    }

    std::puts (sawPlaying ? "lanzamiento: las celdas de la escena 1 estan sonando" : "lanzamiento: NO arrancaron");
    CHECK (sawPlaying);

    // cambiar de escena: la 2 reemplaza a la 1 en la batería y el piano se calla
    loop.launchScene (1);
    bool switched = false;
    const auto t1 = juce::Time::getMillisecondCounter();

    while (juce::Time::getMillisecondCounter() - t1 < 8000 && ! switched)
    {
        juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
        switched = loop.getCell (*kit, 1).playing && ! loop.getCell (*kit, 0).playing && ! loop.getCell (*piano, 0).playing;
    }

    CHECK (switched);
    loop.stopAll();
    session.stop();
}

// Un teclado (virtual): pads al canal 10, PROG CHANGE, perillas y grabacion en tiempo real.
static void testKeyboardFlow()
{
    auto root = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("zapada-test-root3");
    root.deleteRecursively();
    Session::setRootFolderForTests (root);

    auto enginePtr = createEngine();
    auto& engine = *enginePtr;
    Session session (engine);
    auto& kb = session.getKeyboards();

    const auto id = kb.addVirtualKeyboard ("Teclado de prueba");
    CHECK (id.isNotEmpty());

    if (id.isEmpty())
        return;

    const ConnectedKeyboard* k = nullptr;

    for (auto& c : kb.getConnected())
        if (c.recordId == id)
            k = &c;

    CHECK (k != nullptr);

    if (k == nullptr)
        return;

    const auto kbTrackId = k->trackId;
    auto pump = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };

    // perilla K1 = volumen de la pista
    kb.simulateMessage (id, juce::MidiMessage::controllerEvent (1, 70, 127));
    pump (80);
    CHECK (session.findTrack (kbTrackId) != nullptr && session.getVolume (*session.findTrack (kbTrackId)) > 0.98f);

    // PROG CHANGE 5 -> el sexto favorito (cuerdas)
    kb.simulateMessage (id, juce::MidiMessage::programChange (10, 5));
    pump (80);
    CHECK (kb.getRecord (id)->instrumentId == "gm:48");

    // los pads (canal 10) crean la pista de bateria y la tocan
    CHECK (! kb.getConnected().front().drumTrackId.isValid());
    kb.simulateMessage (id, juce::MidiMessage::noteOn (10, 36, (juce::uint8) 110));
    pump (120);
    CHECK (kb.getConnected().front().drumTrackId.isValid());
    kb.simulateMessage (id, juce::MidiMessage::noteOff (10, 36));

    auto* drumTrack = session.findTrack (kb.getConnected().front().drumTrackId);
    CHECK (drumTrack != nullptr && kindOf (*drumTrack) == TrackKind::drums);

    if (engine.getDeviceManager().deviceManager.getCurrentAudioDevice() == nullptr)
    {
        std::puts ("(se omite la grabacion en tiempo real: no hay dispositivo de audio)");
        return;
    }

    // grabar: un compas de cuenta no, tocar una nota de teclas y dos golpes de pad
    session.setCountIn (false);
    session.rewind();
    session.toggleRecord();
    pump (500);
    CHECK (session.isRecording());

    kb.simulateMessage (id, juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100));
    pump (500);
    kb.simulateMessage (id, juce::MidiMessage::noteOff (1, 60));
    kb.simulateMessage (id, juce::MidiMessage::noteOn (10, 38, (juce::uint8) 120));
    pump (150);
    kb.simulateMessage (id, juce::MidiMessage::noteOff (10, 38));
    pump (300);
    session.toggleRecord();
    pump (200);
    CHECK (! session.isRecording());

    auto notesOn = [&] (te::EditItemID trackId, int pitch, double& startSec, double& lenSec)
    {
        int count = 0;

        if (auto* t = session.findTrack (trackId))
            for (auto* c : t->getClips())
                if (auto* mc = dynamic_cast<te::MidiClip*> (c))
                    for (auto* n : mc->getSequence().getNotes())
                        if (n->getNoteNumber() == pitch)
                        {
                            ++count;
                            const double bpm = session.getTempo();
                            startSec = c->getPosition().getStart().inSeconds() + n->getStartBeat().inBeats() * 60.0 / bpm;
                            lenSec = n->getLengthBeats().inBeats() * 60.0 / bpm;
                        }

        return count;
    };

    double start = -1.0, len = -1.0;
    CHECK (notesOn (kbTrackId, 60, start, len) == 1);
    std::puts (("nota grabada en teclas: empieza " + juce::String (start, 2) + " s, dura " + juce::String (len, 2) + " s (se tocó a ~0.5 s, 0.5 s)").toRawUTF8());
    CHECK (start >= 0.2 && start < 1.4);
    CHECK (len > 0.3 && len < 0.8);

    double ds = -1.0, dl = -1.0;
    CHECK (notesOn (kb.getConnected().front().drumTrackId, 38, ds, dl) == 1);
    CHECK (ds > start + 0.3 && ds < start + 1.2);

    // las notas de la bateria no se mezclan con las teclas
    double x = 0.0, y = 0.0;
    CHECK (notesOn (kbTrackId, 38, x, y) == 0);
}

// Grabacion de audio por la entrada 1 (si esta PC tiene alguna entrada de audio).
static void testAudioRecording()
{
    auto root = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("zapada-test-root4");
    root.deleteRecursively();
    Session::setRootFolderForTests (root);

    auto enginePtr = createEngine();
    auto& engine = *enginePtr;
    Session session (engine);
    auto pump = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };

    auto* dev = engine.getDeviceManager().deviceManager.getCurrentAudioDevice();

    if (dev == nullptr || ! session.hasAudioInput() || dev->getActiveInputChannels().isZero())
    {
        std::puts ("(se omite la grabacion de audio: no hay entradas de audio)");
        return;
    }

    std::puts (("entradas de audio: " + juce::String (engine.getDeviceManager().getNumWaveInDevices())).toRawUTF8());

    auto* track = session.addAudioTrack (0);
    CHECK (track != nullptr);

    if (track == nullptr)
        return;

    session.setCountIn (false);
    session.setArmed (*track, true);
    session.rewind();
    session.toggleRecord();
    pump (1800);
    CHECK (session.isRecording());
    session.toggleRecord();
    pump (800);

    int waveClips = 0;
    double length = 0.0;

    for (auto* c : track->getClips())
        if (auto* wc = dynamic_cast<te::WaveAudioClip*> (c))
        {
            ++waveClips;
            length = wc->getPosition().getLength().inSeconds();
            std::puts (("clip de audio grabado: " + juce::String (length, 2) + " s en " + wc->getAudioFile().getFile().getFullPathName()).toRawUTF8());
            CHECK (wc->getAudioFile().getFile().existsAsFile());
        }

    CHECK (waveClips == 1);
    CHECK (length > 1.0 && length < 3.5);
}

// Bancos .sf2 que agrega el usuario aparecen solos en el selector.
static void testUserBanks()
{
    const juce::File sf2 (ZAPADA_SF2_PATH);

    if (! sf2.existsAsFile())
        return;

    auto lib = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("zapada-test-lib");
    lib.deleteRecursively();
    lib.createDirectory();
    CHECK (sf2.copyFileTo (lib.getChildFile ("Mi banco.sf2")));
    BuiltInInstruments::setLibraryFolderForTests (lib);

    auto presets = readSf2Presets (lib.getChildFile ("Mi banco.sf2"));
    CHECK (presets.size() > 250);

    auto enginePtr = createEngine();
    BuiltInInstruments inst (*enginePtr);
    CHECK (inst.getNumUserBanks() == 1);
    const auto* violin = inst.find ("sf2:Mi banco.sf2:0:40");
    CHECK (violin != nullptr);

    if (violin != nullptr)
        CHECK (violin->category.startsWith ("Banco: "));

    CHECK (inst.find ("sf2:Mi banco.sf2:128:0") != nullptr);

    // se puede cargar en una pista
    auto edit = te::createEmptyEdit (*enginePtr, juce::File::createTempFile (".tracktionedit"));
    edit->ensureNumberOfAudioTracks (1);
    auto* track = te::getAudioTracks (*edit)[0];
    CHECK (inst.loadInto (*track, "sf2:Mi banco.sf2:0:40"));
    auto* plugin = BuiltInInstruments::findSf2 (*track);
    CHECK (plugin != nullptr && plugin->getProgram() == 40);

    BuiltInInstruments::setLibraryFolderForTests ({});
    lib.deleteRecursively();
}

static void testHotplugStability()
{
    auto devs = juce::MidiInput::getAvailableDevices();
    std::puts (("dispositivos MIDI de entrada: " + juce::String (devs.size())).toRawUTF8());

    for (auto& d : devs)
        std::puts (("  - " + d.name + "  [" + d.identifier + "]").toRawUTF8());

    auto root = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("zapada-test-root5");
    root.deleteRecursively();
    Session::setRootFolderForTests (root);
    auto enginePtr = createEngine();
    Session session (*enginePtr);
    std::vector<int> counts;

    for (int i = 0; i < 6; ++i)
    {
        counts.push_back ((int) session.getKeyboards().getConnected().size());
        juce::MessageManager::getInstance()->runDispatchLoopUntil (700);
    }

    juce::String line = "teclados conectados en el tiempo:";

    for (auto c : counts)
        line << " " << c;

    std::puts (line.toRawUTF8());
}

static float rmsBetween (const juce::File& wav, double from, double to)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (wav));

    if (r == nullptr)
        return -1.0f;

    const auto a = (juce::int64) (from * r->sampleRate), n = (juce::int64) ((to - from) * r->sampleRate);
    juce::AudioBuffer<float> b ((int) r->numChannels, (int) n);
    r->read (&b, 0, (int) n, a, true, true);
    return b.getRMSLevel (0, 0, (int) n);
}

static std::vector<juce::String> chainTypes (Session& session, te::AudioTrack* t)
{
    std::vector<juce::String> out;

    for (auto* p : session.getChainInserts (t))
        out.push_back (p->getPluginType());

    return out;
}

// Cadena de efectos libre (orden, posicion, master) y curvas de automatizacion.
static void testEffectChainAndAutomation()
{
    auto root = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("zapada-test-root6");
    root.deleteRecursively();
    Session::setRootFolderForTests (root);

    auto enginePtr = createEngine();
    auto& engine = *enginePtr;
    Session session (engine);

    auto* piano = session.addInstrumentTrack ("gm:16");
    CHECK (piano != nullptr);

    if (piano == nullptr)
        return;

    // acorde largo para poder medir el volumen en distintos momentos
    auto clip = te::insertMIDIClip (*piano, "largo", tracktion::TimeRange (session.toTime (0.0), session.toTime (6.0)));
    MidiCapture::fillClip (*clip, { { 60, 100, 0.0, 5.5 }, { 64, 100, 0.0, 5.5 }, { 67, 100, 0.0, 5.5 } }, 0.0, 0.0);

    // --- cadena: [reverb, chorus, distorsion] y se mueve el chorus al principio
    CHECK (session.addInsertAt (piano, "distortion", -1) != nullptr);
    CHECK (session.addInsertAt (piano, "reverb", 0) != nullptr);
    auto* chorus = session.addInsertAt (piano, "chorus", 1);
    CHECK (chorus != nullptr);

    auto types = chainTypes (session, piano);
    CHECK (types.size() == 3);
    CHECK (types[0] == te::ReverbPlugin::xmlTypeName && types[1] == te::ChorusPlugin::xmlTypeName && types[2] == DistortionPlugin::xmlTypeName);

    session.moveInsert (piano, *chorus, 0);
    types = chainTypes (session, piano);
    CHECK (types[0] == te::ChorusPlugin::xmlTypeName && types[1] == te::ReverbPlugin::xmlTypeName && types[2] == DistortionPlugin::xmlTypeName);

    session.moveInsert (piano, *chorus, 2);
    types = chainTypes (session, piano);
    CHECK (types[2] == te::ChorusPlugin::xmlTypeName && types[0] == te::ReverbPlugin::xmlTypeName);

    // los 3 efectos propios + el master
    CHECK (session.addInsertAt (piano, "tremolo", -1) != nullptr);
    CHECK (session.addInsertAt (piano, "lofi", -1) != nullptr);
    CHECK (session.addInsertAt (nullptr, "eq", -1) != nullptr);
    CHECK (session.getChainInserts (nullptr).size() == 1);

    // el limitador del master sigue siendo lo ultimo
    {
        auto& master = session.getChain (nullptr);
        int eq = -1, lim = -1;

        for (auto* p : master)
        {
            if (p->getPluginType() == te::EqualiserPlugin::xmlTypeName)  eq = master.indexOf (p);
            if (p->getPluginType() == LimiterPlugin::xmlTypeName)        lim = master.indexOf (p);
        }

        CHECK (eq >= 0 && lim > eq);
    }

    // hasta el limite
    while ((int) session.getChainInserts (piano).size() < maxInserts)
    {
        const auto before = session.getChainInserts (piano).size();
        auto* added = session.addInsertAt (piano, "eq", -1);
        CHECK (added != nullptr);
        CHECK (session.getChainInserts (piano).size() == before + 1);

        if (added == nullptr || session.getChainInserts (piano).size() != before + 1)
            break;
    }

    CHECK (session.getChainInserts (piano).size() == (size_t) maxInserts);
    CHECK (session.addInsertAt (piano, "eq", -1) == nullptr);

    // se quitan todos menos el distorsion para medir cada cosa por separado
    for (auto* p : session.getChainInserts (piano))
        if (p->getPluginType() != DistortionPlugin::xmlTypeName)
            session.removeChainInsert (piano, *p);

    CHECK (session.getChainInserts (piano).size() == 1);

    // --- el sonido sale con efectos propios
    juce::String err;
    auto fx = root.getChildFile ("efectos.wav");
    CHECK (session.exportWav (fx, 16, err));
    const float distRms = rmsBetween (fx, 0.5, 3.0);
    std::puts (("con distorsion: rms " + juce::String (distRms, 4)).toRawUTF8());
    CHECK (distRms > 0.01f);

    // --- automatizacion: el volumen sube de casi nada a casi todo en 4 segundos
    for (auto* p : session.getChainInserts (piano))
        session.removeChainInsert (piano, *p);

    auto flat = root.getChildFile ("plano.wav");
    CHECK (session.exportWav (flat, 16, err));
    const float flatEarly = rmsBetween (flat, 0.3, 0.9), flatLate = rmsBetween (flat, 3.6, 4.2);
    CHECK (flatEarly > 0.01f && flatLate > 0.01f);
    CHECK (std::abs (flatLate / flatEarly - 1.0f) < 0.6f);        // sin curva, parejo (el piano decae un poco)

    auto targets = session.getAutomationTargets (*piano);
    CHECK (targets.size() >= 4);
    CHECK (targets[0].label == "Volumen");
    auto vol = targets[0].resolve();
    CHECK (vol != nullptr);

    if (vol == nullptr)
        return;

    auto& curve = vol->getCurve();
    auto* um = &session.getEdit().getUndoManager();
    curve.addPoint (session.toTime (0.0), vol->valueRange.convertFrom0to1 (0.02f), 0.0f, um);
    curve.addPoint (session.toTime (4.0), vol->valueRange.convertFrom0to1 (0.8f), 0.0f, um);
    CHECK (curve.getNumPoints() == 2);
    CHECK (vol->hasAutomationPoints());

    auto auto1 = root.getChildFile ("automatizado.wav");
    CHECK (session.exportWav (auto1, 16, err));
    const float early = rmsBetween (auto1, 0.3, 0.9), late = rmsBetween (auto1, 3.6, 4.2);
    std::puts (("automatizacion de volumen: principio " + juce::String (early, 4) + ", final " + juce::String (late, 4)).toRawUTF8());
    CHECK (late > early * 4.0f);

    // la curva se guarda con el proyecto (antes se sueltan las referencias, como hace la interfaz)
    vol = nullptr;
    clip = nullptr;
    targets.clear();
    session.saveProject();
    const auto file = session.getProjectFile();
    CHECK (session.openProject (file));
    auto* again = session.getTracks().empty() ? nullptr : session.getTracks().front();
    CHECK (again != nullptr);

    if (again != nullptr)
    {
        auto t2 = session.getAutomationTargets (*again);
        auto v2 = t2[0].resolve();
        CHECK (v2 != nullptr && v2->getCurve().getNumPoints() == 2);
    }
}

// Grabar audio directo en una celda del modo Loop (sin cortar lo que suena).
static void testAudioLoopRecording()
{
    auto root = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("zapada-test-root7");
    root.deleteRecursively();
    Session::setRootFolderForTests (root);

    auto enginePtr = createEngine();
    auto& engine = *enginePtr;
    Session session (engine);
    LoopController loop (session);

    auto* dev = engine.getDeviceManager().deviceManager.getCurrentAudioDevice();

    if (dev == nullptr || ! session.hasAudioInput() || dev->getActiveInputChannels().isZero())
    {
        std::puts ("(se omite la grabacion de audio en celdas: no hay entradas de audio)");
        return;
    }

    auto* mic = session.addAudioTrack (0);
    CHECK (mic != nullptr);

    if (mic == nullptr)
        return;

    session.onMessage = [] (const juce::String& m) { std::puts (("  mensaje: " + m).toRawUTF8()); };
    session.setArmed (*mic, false);


    waitForAudioToSettle();
    loop.setBars (1);
    loop.recordCell (*mic, 0);
    CHECK (loop.isRecordingAny());

    bool done = false;
    const auto t0 = juce::Time::getMillisecondCounter();

    while (juce::Time::getMillisecondCounter() - t0 < 14000 && ! done)
    {
        juce::MessageManager::getInstance()->runDispatchLoopUntil (30);
        done = ! loop.isRecordingAny() && loop.getCell (*mic, 0).clip != nullptr;
    }

    CHECK (done);

    auto cell = loop.getCell (*mic, 0);
    auto* wave = dynamic_cast<te::WaveAudioClip*> (cell.clip);
    CHECK (wave != nullptr);

    if (wave != nullptr)
    {
        const double len = wave->getPosition().getLength().inSeconds();
        std::puts (("loop de audio grabado en la celda: " + juce::String (len, 2) + " s (un compas = 2.40 s)").toRawUTF8());
        CHECK (len > 2.0 && len < 2.8);
        CHECK (wave->getAudioFile().getFile().existsAsFile());
    }

    // no quedaron clips sueltos en la linea de tiempo de la pista
    CHECK (mic->getClips().isEmpty());

    // y la celda queda lanzada en bucle
    bool playing = false;
    const auto t1 = juce::Time::getMillisecondCounter();

    while (juce::Time::getMillisecondCounter() - t1 < 6000 && ! playing)
    {
        juce::MessageManager::getInstance()->runDispatchLoopUntil (30);
        playing = loop.getCell (*mic, 0).playing;
    }

    CHECK (playing);
    loop.stopAll();
    session.stop();
}


int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    std::setvbuf (stdout, nullptr, _IONBF, 0);

    testKeyboardMatching();
    testRegistryPersistence();
    testPreferredDevice();
    testSf2Instruments();
    testHotplugStability();
    testUserBanks();
    testLimiter();
    testMidiCapture();
    testSessionExport();
    testLoopMode();
    testEffectChainAndAutomation();
    testKeyboardFlow();
    testAudioRecording();
    testAudioLoopRecording();

    if (argc > 1)
    {
        testSfizzRender (juce::File (juce::String::fromUTF8 (argv[1])));
    }
    else
    {
        // sin argumento: se fabrica un SFZ de prueba con un seno de 440 Hz
        auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("zapada-test-sfz");
        dir.createDirectory();
        auto wav = dir.getChildFile ("tone.wav");
        wav.deleteFile();

        {
            juce::WavAudioFormat format;
            std::unique_ptr<juce::AudioFormatWriter> writer (format.createWriterFor (new juce::FileOutputStream (wav), 48000.0, 1, 16, {}, 0));
            juce::AudioBuffer<float> tone (1, 48000);

            for (int i = 0; i < tone.getNumSamples(); ++i)
                tone.setSample (0, i, 0.5f * std::sin (juce::MathConstants<float>::twoPi * 440.0f * (float) i / 48000.0f));

            writer->writeFromAudioSampleBuffer (tone, 0, tone.getNumSamples());
        }

        auto sfz = dir.getChildFile ("tone.sfz");
        sfz.replaceWithText ("<region> sample=tone.wav key=60 loop_mode=loop_continuous\n");
        testSfizzRender (sfz);
    }

    if (failures == 0)
        std::printf ("OK: todos los tests pasaron\n");

    return failures == 0 ? 0 : 1;
}
