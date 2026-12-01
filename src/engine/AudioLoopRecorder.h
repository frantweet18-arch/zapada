#pragma once

#include "Session.h"

namespace zapada
{
/** Graba un trozo de lo que entra por la interfaz de audio, empezando justo en un punto del proyecto.
    Se usa en el modo Loop: no toca el transporte, así que lo demás sigue sonando. */
class AudioLoopRecorder : public juce::AudioIODeviceCallback
{
public:
    explicit AudioLoopRecorder (Session&);
    ~AudioLoopRecorder() override;

    enum class State { idle, waiting, capturing, done, failed };

    /** Arma la grabación: de `startSeconds` a `endSeconds` del proyecto, por la n-ésima entrada activa. */
    bool start (int inputIndex, double startSeconds, double endSeconds);
    void cancel();

    State getState() const noexcept         { return state.load(); }
    double getSampleRate() const noexcept   { return sampleRate; }
    int getFramesWritten() const noexcept   { return written.load(); }
    juce::String debugInfo() const;

    /** Cuando terminó: lo grabado (mono). Vuelve a idle. */
    bool takeResult (juce::AudioBuffer<float>& out);

    // juce::AudioIODeviceCallback
    void audioDeviceIOCallbackWithContext (const float* const* inputChannelData, int numInputChannels,
                                           float* const* outputChannelData, int numOutputChannels,
                                           int numSamples, const juce::AudioIODeviceCallbackContext&) override;
    void audioDeviceAboutToStart (juce::AudioIODevice*) override {}
    void audioDeviceStopped() override {}

private:
    Session& session;
    juce::AudioBuffer<float> store;
    std::atomic<State> state { State::idle };
    std::atomic<int> written { 0 };
    std::atomic<int> channel { 0 };
    std::atomic<double> startAt { 0.0 };
    double sampleRate = 48000.0;
    int totalFrames = 0;
    double roundTrip = 0.0;
    std::atomic<int> callbacks { 0 }, noClock { 0 }, noChannel { 0 }, tooEarly { 0 };
    std::atomic<double> lastBlockEdit { 0.0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioLoopRecorder)
};
} // namespace zapada
