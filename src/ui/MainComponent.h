#pragma once

#include "KeyboardCard.h"
#include "engine/AudioSetup.h"
#include "engine/BuiltInInstruments.h"
#include "engine/KeyboardManager.h"
#include <memory>

namespace zapada
{
/** Pantalla principal de la etapa 0: teclados conectados, estado del audio y latencia. */
class MainComponent : public juce::Component,
                      private juce::Timer
{
public:
    explicit MainComponent (te::Engine&);
    ~MainComponent() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void rebuildCards();
    void askInstrumentFor (const juce::String& recordId, bool isNewKeyboard);
    void setLatency (LatencyMode);
    void refreshStatus();
    void timerCallback() override   { refreshStatus(); }

    te::Engine& engine;
    std::unique_ptr<te::Edit> edit;
    std::unique_ptr<BuiltInInstruments> instruments;
    std::unique_ptr<KeyboardManager> keyboards;

    juce::Label title { {}, "Zapada" };
    juce::Label audioStatus;
    juce::TextButton lowLatency { "Latencia baja" }, normalLatency { "Normal" }, safeLatency { "Segura" };
    juce::Label emptyHint { {}, "Enchufá un teclado MIDI y listo: se asigna solo." };
    juce::TextEditor devicesBox;
    juce::OwnedArray<KeyboardCard> cards;
    LatencyMode latency = LatencyMode::normal;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
} // namespace zapada
