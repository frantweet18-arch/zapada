#include "SettingsDialog.h"
#include "engine/Text.h"
#include "engine/Diagnostics.h"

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
        "Banco de instrumentos General MIDI: GeneralUser GS, de S. Christian Collins.\n"
        "https://www.schristiancollins.com/generaluser\n"
        "Licencia: uso libre para música y para incluirlo en programas, con atribución. Los samples\n"
        "heredan los derechos de sus orígenes, que permiten el uso en producción musical.\n"
        "\n"
        "─── Motor y bibliotecas ───\n"
        "Tracktion Engine (GPLv3) · Tracktion Software Corporation\n"
        "JUCE (AGPLv3) · Raw Material Software\n"
        "TinySoundFont (MIT) · Bernhard Schelling, basado en SFZero de Steve Folta\n"
        "sfizz (BSD-2-Clause) · SFZ Tools\n"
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
        text.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 13.0f, juce::Font::plain));
        addAndMakeVisible (text);
        refresh();
    }

    void refresh()
    {
        juce::String t = juce::String::fromUTF8 (
            "Cada teclado que enchufás se asigna solo a su propio instrumento y se acuerda para siempre.\n\n"
            "Akai MPK mini mk3 (y parecidos):\n"
            "  • Teclas (canal 1): tocan el instrumento del teclado.\n"
            "  • Pads en modo notas (canal 10): tocan una batería en su propia pista.\n"
            "  • Pads en modo PROG CHANGE (0 a 15): eligen uno de 16 instrumentos favoritos\n"
            "    (se cambian con el menú ··· de la tarjeta del teclado).\n"
            "  • Perillas K1 a K8 (CC 70 a 77): K1 volumen, K2 paneo, K3 reverb, K4 eco.\n\n"
            "Dispositivos que ve Zapada ahora:\n\n");

        t += describeDevices (session.getEngine());
        text.setText (t, false);
    }

    void resized() override   { text.setBounds (getLocalBounds().reduced (12)); }

private:
    Session& session;
    juce::TextEditor text;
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
        t << u8"Zapada trae 128 instrumentos General MIDI y 10 baterías (GeneralUser GS)."_s << "\n\n";
        t << u8"Para sumar más sonidos, copiá bancos SoundFont (.sf2) gratuitos a la carpeta de sonidos y apretá «Buscar de nuevo». Cada banco aparece en el selector de instrumentos bajo «Banco: nombre»."_s << "\n\n";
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
SettingsDialog::SettingsDialog (Session& s)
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
    setSize (760, 600);
    startTimer (2000);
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
    auto* content = new SettingsDialog (s);
    content->tabs.setCurrentTabIndex ((int) initial);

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
