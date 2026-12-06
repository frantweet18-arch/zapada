#include "SettingsDialog.h"
#include "engine/Text.h"
#include "engine/Diagnostics.h"
#include "plugins/LiveSynthPlugin.h"

namespace zapada
{
juce::String getCreditsText()
{
    return juce::String::fromUTF8 (
        "ZAPADA " ZAPADA_VERSION "\n"
        "Un DAW simple para tocar enseguida. Software libre, licencia GPLv3.\n"
        "Código: https://github.com/frantweet18-arch/zapada\n"
        "\n"
        "─── Sonidos ───\n"
        "Banco General MIDI: GeneralUser GS, de S. Christian Collins (uso libre con atribución).\n"
        "https://www.schristiancollins.com/generaluser\n"
        "\n"
        "Piano de cola: Salamander Grand Piano V3 (Yamaha C5), de Alexander Holm.\n"
        "Licencia CC-BY 3.0. Versión de FreePats (freepats.zenvoid.org), reducida para Zapada\n"
        "(8 capas de velocidad, notas recortadas con fundido, 16 bits).\n"
        "\n"
        "Piano vertical: Upright Piano KW (Kawai), de Gonzalo y Roberto, FreePats. Dominio público (CC0).\n"
        "\n"
        "DX7: los cartuchos de fábrica ROM1A a ROM4B del Yamaha DX7 (256 sonidos).\n"
        "Yamaha y DX7 son marcas de Yamaha Corporation; Zapada no tiene relación con Yamaha.\n"
        "\n"
        "─── Motor y bibliotecas ───\n"
        "Tracktion Engine (GPLv3) · Tracktion Software Corporation\n"
        "JUCE (AGPLv3) · Raw Material Software\n"
        "Motor del DX7: Dexed 0.9.4 de Pascal Gauthier (GPLv3), sobre Music Synthesizer for\n"
        "Android de Google (Apache 2.0) · https://github.com/asb2m10/dexed\n"
        "TinySoundFont (MIT) · Bernhard Schelling, basado en SFZero de Steve Folta\n"
        "sfizz (BSD-2-Clause) · SFZ Tools\n"
        "Tipografía Inter (SIL Open Font License 1.1) · The Inter Project Authors\n"
        "\n"
        "Zapada se entrega SIN GARANTÍA. Podés copiarlo, estudiarlo y modificarlo\n"
        "bajo los términos de la GPLv3.\n");
}

//==============================================================================
class SettingsDialog::AudioPage : public juce::Component
{
public:
    explicit AudioPage (Session& s)
        : session (s),
          selector (s.getEngine().getDeviceManager().deviceManager, 0, 2, 0, 2, false, false, true, false)
    {
        title.setFont (juce::FontOptions (16.0f, juce::Font::bold));
        addAndMakeVisible (title);

        status.setFont (juce::FontOptions (14.0f));
        status.setColour (juce::Label::textColourId, theme::dim);
        addAndMakeVisible (status);

        help.setFont (juce::FontOptions (13.5f));
        help.setColour (juce::Label::textColourId, theme::dim);
        help.setText (u8"La Behringer UMC22 se elige sola al enchufarla (48 kHz). Entrada 1 = micrófono (XLR), entrada 2 = guitarra.\n"_s
                      u8"Si la UMC22 tiene DIRECT MONITOR prendido, dejá apagado «Escuchar» en las pistas de audio para no oírte doble."_s,
                      juce::dontSendNotification);
        addAndMakeVisible (help);

        for (auto* b : { &low, &normal, &safe })
        {
            b->setClickingTogglesState (true);
            b->setRadioGroupId (31);
            addAndMakeVisible (b);
        }

        low.onClick    = [this] { session.setLatency (LatencyMode::low);    refresh(); };
        normal.onClick = [this] { session.setLatency (LatencyMode::normal); refresh(); };
        safe.onClick   = [this] { session.setLatency (LatencyMode::safe);   refresh(); };
        low.setTooltip (u8"64 muestras: la menor latencia, pide más a la computadora"_s);
        normal.setTooltip ("128 muestras: lo recomendado");
        safe.setTooltip ("256 muestras: si se escuchan cortes o chasquidos");

        reconnect.onClick = [this] { AudioSetup::apply (session.getEngine(), session.getLatency()); refresh(); };
        addAndMakeVisible (reconnect);
        addAndMakeVisible (selector);
        refresh();
    }

    void refresh()
    {
        status.setText (AudioSetup::describeCurrentDevice (session.getEngine()), juce::dontSendNotification);
        low.setToggleState (session.getLatency() == LatencyMode::low, juce::dontSendNotification);
        normal.setToggleState (session.getLatency() == LatencyMode::normal, juce::dontSendNotification);
        safe.setToggleState (session.getLatency() == LatencyMode::safe, juce::dontSendNotification);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (16, 12);
        title.setBounds (r.removeFromTop (24));
        status.setBounds (r.removeFromTop (22));
        r.removeFromTop (6);
        help.setBounds (r.removeFromTop (52));
        r.removeFromTop (6);

        auto row = r.removeFromTop (34);
        low.setBounds (row.removeFromLeft (150));
        row.removeFromLeft (6);
        normal.setBounds (row.removeFromLeft (110));
        row.removeFromLeft (6);
        safe.setBounds (row.removeFromLeft (110));
        row.removeFromLeft (16);
        reconnect.setBounds (row.removeFromLeft (180));

        r.removeFromTop (10);
        selector.setBounds (r);
    }

private:
    Session& session;
    juce::Label title { {}, "Audio" }, status, help;
    juce::TextButton low { "Latencia baja (64)" }, normal { "Normal (128)" }, safe { "Segura (256)" },
                     reconnect { "Buscar la interfaz de nuevo" };
    juce::AudioDeviceSelectorComponent selector;
};

//==============================================================================
class SettingsDialog::KeyboardsPage : public juce::Component
{
public:
    explicit KeyboardsPage (Session& s) : session (s)
    {
        text.setMultiLine (true);
        text.setReadOnly (true);
        text.setScrollbarsShown (true);
        text.setFont (juce::FontOptions (14.0f));
        addAndMakeVisible (text);

        testKeys.onClick = [this]
        {
            // toca un acorde corto en las teclas de cada teclado (para saber si llega sonido)
            auto& kb = session.getKeyboards();

            for (auto& k : kb.getConnected())
                if (auto* synth = kb.getKeysSynth (k.recordId))
                    for (int n : { 60, 64, 67 })
                        synth->pushLiveMidi (juce::MidiMessage::noteOn (1, n, (juce::uint8) 96));

            juce::Timer::callAfterDelay (700, [sp = &session]
            {
                auto& kb2 = sp->getKeyboards();

                for (auto& k : kb2.getConnected())
                    if (auto* synth = kb2.getKeysSynth (k.recordId))
                        for (int n : { 60, 64, 67 })
                            synth->pushLiveMidi (juce::MidiMessage::noteOff (1, n));
            });
        };

        fixVolume.onClick = [this]
        {
            auto& kb = session.getKeyboards();

            for (auto& k : kb.getConnected())
                if (auto* t = kb.getActiveTrack (k))
                {
                    session.setVolume (*t, te::decibelsToVolumeFaderPosition (0.0f));
                    t->setMute (false);
                }

            refresh();
        };

        addAndMakeVisible (testKeys);
        addAndMakeVisible (fixVolume);
        refresh();
    }

    void refresh()
    {
        auto& kb = session.getKeyboards();
        juce::String t;

        if (kb.getConnected().empty())
        {
            t << u8"No hay ningún teclado conectado. Enchufalo por USB: aparece solo en uno o dos segundos.\n\n"_s;
        }

        for (auto& k : kb.getConnected())
        {
            const auto st = kb.getStatus (k.recordId);
            t << k.name << u8"  —  "_s << (st.portOpen ? "conectado" : u8"no se pudo abrir el puerto (¿lo usa otro programa?)"_s)
              << ", " << st.messages << (st.messages == 1 ? " mensaje recibido\n" : " mensajes recibidos\n");

            juce::String sound = "?";

            if (auto* info = session.getInstruments().find (st.keysSound))
                sound = info->label;

            t << "   Teclas: " << sound << u8"  ·  "_s << (st.keysReady ? "listo" : u8"NO CARGÓ"_s)
              << u8"  ·  volumen "_s << juce::String (juce::Decibels::gainToDecibels (te::volumeFaderPositionToGain (st.keysVolume)), 1) << " dB"
              << (st.keysMuted ? u8"  ·  SILENCIADA"_s : juce::String())
              << u8"  ·  señal "_s << (st.keysPeak > 0.0005f ? juce::String (juce::Decibels::gainToDecibels (st.keysPeak), 0) + " dB" : juce::String ("ninguna ahora")) << "\n";

            t << "   Pads: " << (k.drumTrackId.isValid() ? (st.padsReady ? "listos" : u8"NO CARGÓ"_s) : juce::String (u8"todavía no se usaron"_s)) << "\n";

            if (st.keysVolume < 0.35f)
                t << u8"   ⚠ El volumen de las teclas está muy bajo: apretá «Subir el volumen de las teclas».\n"_s;

            if (st.keysMuted)
                t << u8"   ⚠ La pista de las teclas está silenciada (botón M).\n"_s;

            if (! st.keysReady)
                t << u8"   ⚠ El instrumento de las teclas no cargó: elegí otro en la tarjeta del teclado.\n"_s;

            if (st.keysReceived > 0 && st.keysBlocks == 0)
                t << u8"   ⚠ Llegan notas pero el audio no está corriendo: revisá la pestaña Audio.\n"_s;

            auto recent = kb.getRecentMessages (k.recordId, 8);
            t << u8"   Lo último que mandó:\n"_s;

            if (recent.empty())
                t << u8"      (nada todavía: tocá una tecla)\n"_s;

            for (auto& e : recent)
                t << "      " << e.describe() << "\n";

            t << "\n";
        }

        t << juce::String::fromUTF8 (
            "Cómo se usa un Akai MPK mini mk3 (y parecidos):\n"
            "  • Teclas (canal 1): tocan el instrumento del teclado.\n"
            "  • Pads en modo notas (canal 10): tocan una batería en su propia pista.\n"
            "  • Pads en modo PROG CHANGE (0 a 15): eligen uno de 16 instrumentos favoritos\n"
            "    (se cambian con el menú ··· de la tarjeta del teclado).\n"
            "  • Perillas K1 a K4: volumen, paneo, reverb y eco de las teclas. Toman el control recién\n"
            "    cuando pasan por el valor actual, así rozarlas no deja muda la pista.\n");

        if (t != lastText)
        {
            lastText = t;
            text.setText (t, false);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (12);
        auto row = r.removeFromBottom (36);
        testKeys.setBounds (row.removeFromLeft (230));
        row.removeFromLeft (8);
        fixVolume.setBounds (row.removeFromLeft (260));
        r.removeFromBottom (8);
        text.setBounds (r);
    }

private:
    Session& session;
    juce::TextEditor text;
    juce::String lastText;
    juce::TextButton testKeys { u8"Probar el sonido de las teclas"_s }, fixVolume { "Subir el volumen de las teclas" };
};

//==============================================================================
class SettingsDialog::SoundsPage : public juce::Component
{
public:
    explicit SoundsPage (Session& s) : session (s)
    {
        text.setMultiLine (true);
        text.setReadOnly (true);
        text.setFont (juce::FontOptions (14.0f));
        addAndMakeVisible (text);

        openFolder.onClick = [this]
        {
            BuiltInInstruments::getLibraryFolder().createDirectory();
            BuiltInInstruments::getLibraryFolder().revealToUser();
        };
        rescan.onClick = [this] { session.getInstruments().rescanUserBanks(); refresh(); };
        addAndMakeVisible (openFolder);
        addAndMakeVisible (rescan);
        refresh();
    }

    void refresh()
    {
        auto& lib = session.getInstruments();
        juce::String t;
        t << u8"Zapada trae:"_s << "\n";
        t << u8"  • Pianos sampleados: piano de cola Yamaha C5 y piano vertical Kawai, normales y brillantes (rock)."_s << "\n";
        t << u8"  • El Yamaha DX7 con sus 256 sonidos de fábrica originales (E.PIANO 1, E.GRAND, BASS 1…), en la categoría «DX7»."_s << "\n";
        t << u8"  • 128 instrumentos General MIDI y 10 baterías (GeneralUser GS)."_s << "\n\n";
        t << u8"Para sumar más sonidos, copiá bancos SoundFont (.sf2) o instrumentos SFZ gratuitos a la carpeta de sonidos y apretá «Buscar de nuevo». Aparecen en el selector bajo «Banco: nombre» o «Mis sonidos (SFZ)»."_s << "\n\n";
        t << u8"Carpeta de sonidos:"_s << "\n  " << BuiltInInstruments::getLibraryFolder().getFullPathName() << "\n\n";
        t << u8"Bancos propios encontrados: "_s << lib.getNumUserBanks() << "\n";
        t << u8"Instrumentos disponibles en total: "_s << (int) lib.getAll().size();
        text.setText (t, false);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (12);
        auto row = r.removeFromBottom (36);
        openFolder.setBounds (row.removeFromLeft (220));
        row.removeFromLeft (8);
        rescan.setBounds (row.removeFromLeft (180));
        r.removeFromBottom (8);
        text.setBounds (r);
    }

private:
    Session& session;
    juce::TextEditor text;
    juce::TextButton openFolder { u8"Abrir la carpeta de sonidos"_s }, rescan { "Buscar de nuevo" };
};

//==============================================================================
SettingsDialog::SettingsDialog (Session& s, int initialTab)
    : session (s)
{
    auto bg = theme::background;
    tabs.addTab ("Audio", bg, new AudioPage (s), true);
    tabs.addTab ("Teclados y pads", bg, new KeyboardsPage (s), true);
    tabs.addTab ("Sonidos", bg, new SoundsPage (s), true);

    auto* credits = new juce::TextEditor();
    credits->setMultiLine (true);
    credits->setReadOnly (true);
    credits->setFont (juce::FontOptions (14.0f));
    credits->setText (getCreditsText(), false);
    tabs.addTab (u8"Créditos y licencias"_s, bg, credits, true);

    tabs.setTabBarDepth (36);
    addAndMakeVisible (tabs);
    tabs.setCurrentTabIndex (juce::jlimit (0, 3, initialTab));
    setSize (760, 600);
    startTimer (300);
}

void SettingsDialog::timerCallback()
{
    if (auto* k = dynamic_cast<KeyboardsPage*> (tabs.getTabContentComponent (1)))
        k->refresh();
}

void SettingsDialog::resized()
{
    tabs.setBounds (getLocalBounds());
}

void SettingsDialog::show (Session& s, Tab initial)
{
    auto* content = new SettingsDialog (s, (int) initial);

    juce::DialogWindow::LaunchOptions o;
    o.dialogTitle = "Ajustes";
    o.dialogBackgroundColour = theme::background;
    o.content.setOwned (content);
    o.escapeKeyTriggersCloseButton = true;
    o.useNativeTitleBar = true;
    o.resizable = true;
    o.launchAsync();
}
} // namespace zapada
