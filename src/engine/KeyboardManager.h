#pragma once

#include "BuiltInInstruments.h"
#include "KeyboardRegistry.h"
#include <functional>

namespace zapada
{
/** Un teclado conectado ahora mismo. */
struct ConnectedKeyboard
{
    juce::String recordId;
    juce::String deviceId;     // id de dispositivo en Tracktion
    juce::String name;
    te::EditItemID trackId;
};

/** Detecta teclados MIDI al enchufarlos, les arma una pista con su propio
    instrumento y se acuerda de lo que eligió el usuario. */
class KeyboardManager : private juce::ChangeListener,
                        private juce::Timer
{
public:
    KeyboardManager (te::Engine&, te::Edit&, BuiltInInstruments&, juce::File registryFile);
    ~KeyboardManager() override;

    /** Se llama (en el hilo de mensajes) cuando aparece un teclado que nunca se vio. */
    std::function<void (const KeyboardRecord&)> onNewKeyboard;
    /** Se llama cuando cambia la lista de teclados conectados. */
    std::function<void()> onChanged;

    const std::vector<ConnectedKeyboard>& getConnected() const noexcept   { return connected; }
    const KeyboardRecord* getRecord (const juce::String& recordId);

    void setInstrument (const juce::String& recordId, const juce::String& instrumentId);

    /** Revisa los dispositivos MIDI ahora. */
    void sync();

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override { sync(); }
    void timerCallback() override                                   { sync(); }

    te::AudioTrack* findOrCreateTrack (const KeyboardRecord&, const juce::String& deviceName);
    te::AudioTrack* getTrack (const ConnectedKeyboard&);

    te::Engine& engine;
    te::Edit& edit;
    BuiltInInstruments& instruments;
    juce::File registryFile;
    KeyboardRegistry registry;
    std::vector<ConnectedKeyboard> connected;
};
} // namespace zapada
