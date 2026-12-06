#pragma once

#include "Widgets.h"

namespace zapada
{
enum class AppMode { loop, pro };

/** Barra de arriba: modo, transporte, tempo, metrónomo y menú del proyecto. */
class TransportBar : public juce::Component
{
public:
    explicit TransportBar (Session&);

    std::function<void (AppMode)> onModeChanged;
    std::function<void()> onProjectMenu;
    std::function<void()> onSettings;
    std::function<void()> onStopPressed;     // para que el modo Loop también pare sus celdas

    void setMode (AppMode, bool notify);
    AppMode getMode() const noexcept    { return mode; }

    /** 30 veces por segundo: posición, botones encendidos y parpadeo de grabación. */
    void refresh();

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void showRecordMenu();

    Session& session;
    AppMode mode = AppMode::loop;
    bool compactPosition = false;

    juce::Label logo { {}, "Zapada" };
    juce::TextButton loopMode { "Loop" }, proMode { "Pro" };
    IconButton rewind { IconButton::Icon::rewind }, stopB { IconButton::Icon::stop },
               playB { IconButton::Icon::play, theme::good }, recB { IconButton::Icon::record, theme::record };
    juce::Label position;
    juce::Slider tempo;
    juce::Label tempoLabel { {}, "BPM" };
    IconButton metronome { IconButton::Icon::metronome, theme::accent };
    juce::TextButton countIn { "Cuenta" };
    IconButton loopB { IconButton::Icon::loop, theme::accent };
    juce::ComboBox quantise;
    juce::TextButton projectB { "Proyecto" }, settingsB { "Ajustes" };
    juce::Label projectName;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TransportBar)
};
} // namespace zapada
