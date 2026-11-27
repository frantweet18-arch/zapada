#include "engine/AudioSetup.h"
#include "engine/KeyboardRegistry.h"
#include "plugins/SfizzPlugin.h"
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

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    testKeyboardMatching();
    testRegistryPersistence();
    testPreferredDevice();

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
