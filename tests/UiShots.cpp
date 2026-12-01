// Saca capturas de la interfaz con un proyecto de ejemplo. Uso: ZapadaUiShots <carpeta de salida>
#include "engine/LoopController.h"
#include "engine/Text.h"
#include "engine/ZapadaEngine.h"
#include "ui/MainComponent.h"
#include "ui/InstrumentPicker.h"
#include "ui/SettingsDialog.h"

using namespace zapada;

static void pump (int ms)
{
    juce::MessageManager::getInstance()->runDispatchLoopUntil (ms);
}

static void save (juce::Component& c, const juce::File& file)
{
    auto img = c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
    file.deleteFile();
    juce::FileOutputStream out (file);
    juce::PNGImageFormat png;
    png.writeImageToStream (img, out);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    juce::File outDir (argc > 1 ? juce::String::fromUTF8 (argv[1]) : "shots");
    outDir.createDirectory();

    auto root = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("zapada-shots-root");
    root.deleteRecursively();
    Session::setRootFolderForTests (root);

    ZapadaLookAndFeel laf;
    juce::LookAndFeel::setDefaultLookAndFeel (&laf);

    auto engine = createEngine();
    Session session (*engine);
    LoopController filler (session);

    auto* piano = session.addInstrumentTrack ("gm:0");
    auto* bass  = session.addInstrumentTrack ("bass");
    auto* kit   = session.addInstrumentTrack ("drums");
    auto* strings = session.addInstrumentTrack ("gm:48");
    session.addAudioTrack (0);
    piano->setName ("Piano");
    bass->setName ("Bajo");
    kit->setName (u8"Batería"_s);
    strings->setName ("Cuerdas");

    const double bar = session.getBarSeconds();

    auto cell = [&] (te::AudioTrack& t, int scene, int bars, std::vector<MidiCapture::Note> notes)
    {
        if (auto* c = filler.ensureMidiClip (t, scene, bars))
            MidiCapture::fillClip (*c, notes, 0.0, 0.0);
    };

    cell (*piano, 0, 2, { { 60, 100, 0.0, bar }, { 64, 100, 0.0, bar }, { 67, 100, 0.0, bar }, { 62, 100, bar, bar * 2 }, { 65, 100, bar, bar * 2 }, { 69, 100, bar, bar * 2 } });
    cell (*bass, 0, 2, { { 36, 110, 0.0, 0.5 }, { 36, 100, 0.6, 1.0 }, { 43, 110, 1.2, 1.7 }, { 38, 110, bar, bar + 0.5 }, { 38, 100, bar + 1.2, bar + 1.8 } });
    cell (*kit, 0, 1, { { 36, 120, 0.0, 0.1 }, { 42, 80, 0.3, 0.4 }, { 38, 110, 0.6, 0.7 }, { 42, 80, 0.9, 1.0 }, { 36, 120, 1.2, 1.3 }, { 38, 110, 1.8, 1.9 } });
    cell (*piano, 1, 2, { { 65, 100, 0.0, bar }, { 69, 100, 0.0, bar }, { 72, 100, 0.0, bar }, { 67, 100, bar, bar * 2 }, { 71, 100, bar, bar * 2 } });
    cell (*strings, 1, 4, { { 72, 90, 0.0, bar * 2 }, { 76, 90, bar * 2, bar * 4 } });
    cell (*kit, 1, 1, { { 36, 120, 0.0, 0.1 }, { 36, 120, 0.6, 0.7 }, { 38, 110, 1.2, 1.3 } });

    filler.launchScene (0);
    pump (300);

    {
        MainComponent main (session);
        main.setBounds (0, 0, 1240, 780);
        pump (400);
        save (main, outDir.getChildFile ("01-loop.png"));

        // modo Pro con la canción armada
        filler.toSong (2);
        main.setMode (AppMode::pro);
        pump (500);
        save (main, outDir.getChildFile ("02-pro-pistas.png"));

        // piano roll del primer clip del piano
        for (auto* c : piano->getClips())
            if (auto* mc = dynamic_cast<te::MidiClip*> (c))
            {
                main.getProView().editClip (*mc);
                break;
            }

        pump (300);
        save (main, outDir.getChildFile ("03-pro-pianoroll.png"));

        // mezclador con efectos y envíos
        session.addInsert (*piano, "reverb");
        session.addInsert (*piano, "compressor");
        session.addInsert (*bass, "eq");
        session.setSend (*piano, busReverb, 0.5f);
        session.setSend (*strings, busReverb, 0.8f);
        session.setSend (*bass, busDelay, 0.3f);
        session.setPan (*piano, -0.4f);
        session.setVolume (*kit, 0.6f);
        pump (400);
        main.getProView().showTab (true);
        pump (400);
        save (main, outDir.getChildFile ("04-pro-mezclador.png"));

        // cadena de efectos libre
        session.addInsertAt (piano, "distortion", -1);
        session.addInsertAt (piano, "tremolo", 0);
        session.addInsertAt (piano, "lofi", -1);
        session.addInsertAt (nullptr, "eq", -1);
        main.getProView().showEffects();
        main.getProView().getEffects().select (piano->itemID);
        pump (400);
        save (main, outDir.getChildFile ("07-pro-efectos.png"));

        // curva de automatizacion del volumen del piano
        main.getProView().showTab (false);
        {
            auto targets = session.getAutomationTargets (*piano);
            auto vol = targets[0].resolve();
            auto& curve = vol->getCurve();
            auto* um = &session.getEdit().getUndoManager();
            curve.addPoint (session.toTime (0.0), vol->valueRange.convertFrom0to1 (0.1f), 0.0f, um);
            curve.addPoint (session.toTime (4.0), vol->valueRange.convertFrom0to1 (0.9f), 0.6f, um);
            curve.addPoint (session.toTime (8.0), vol->valueRange.convertFrom0to1 (0.5f), 0.0f, um);
            curve.addPoint (session.toTime (12.0), vol->valueRange.convertFrom0to1 (0.8f), -0.6f, um);
            main.getProView().getArrange().showAutomation (piano->itemID, 0);
        }
        pump (500);
        save (main, outDir.getChildFile ("08-pro-automatizacion.png"));
    }

    {
        SettingsDialog dlg (session);
        dlg.setBounds (0, 0, 760, 600);
        pump (200);
        save (dlg, outDir.getChildFile ("05-ajustes.png"));
    }

    {
        InstrumentPicker picker (session.getInstruments(), "gm:0");
        pump (100);
        save (picker, outDir.getChildFile ("06-selector.png"));
    }

    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    return 0;
}
