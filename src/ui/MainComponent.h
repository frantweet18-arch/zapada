#pragma once

#include "KeyboardCard.h"
#include "LoopView.h"
#include "ProView.h"
#include "TransportBar.h"
#include "engine/LoopController.h"
#include <memory>

namespace zapada
{
/** La ventana de Zapada: barra de transporte, teclados conectados y el modo Loop o Pro. */
class MainComponent : public juce::Component,
                      private juce::Timer
{
public:
    explicit MainComponent (Session&);
    ~MainComponent() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    void setMode (AppMode);
    AppMode getMode() const    { return bar.getMode(); }
    void showMessage (const juce::String&);

    // para las pruebas de pantalla
    LoopView& getLoopView()    { return loopView; }
    ProView& getProView()      { return proView; }
    KeyboardStrip& getStrip()  { return strip; }

private:
    void timerCallback() override;
    void rebuildAll();
    void showProjectMenu();
    void askProjectName (const juce::String& title, const juce::String& initial, std::function<void (juce::String)>);
    void exportWav();
    void importAudio();

    Session& session;
    LoopController loop;
    TransportBar bar;
    KeyboardStrip strip;
    LoopView loopView;
    ProView proView;

    juce::Label status;
    juce::String message;
    juce::uint32 messageUntil = 0;
    int tick = 0;
    bool needsRebuild = false;
    bool editReplaced = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
} // namespace zapada
