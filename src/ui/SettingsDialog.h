#pragma once

#include "Widgets.h"
#include <juce_audio_utils/juce_audio_utils.h>

namespace zapada
{
/** Ajustes: audio (UMC22 y latencia), teclados y pads, y créditos de las licencias. */
class SettingsDialog : public juce::Component,
                       private juce::Timer
{
public:
    explicit SettingsDialog (Session&, int initialTab = 0);

    enum Tab { audio = 0, keyboards = 1, sounds = 2, credits = 3 };
    static void show (Session&, Tab initial = audio);

    void resized() override;
    void paint (juce::Graphics& g) override   { g.fillAll (theme::background); }

private:
    void timerCallback() override;

    class AudioPage;
    class KeyboardsPage;
    class SoundsPage;

    Session& session;
    juce::TabbedComponent tabs { juce::TabbedButtonBar::TabsAtTop };
};

/** El texto de créditos y licencias (se usa en el diálogo y se puede mostrar suelto). */
juce::String getCreditsText();
} // namespace zapada
