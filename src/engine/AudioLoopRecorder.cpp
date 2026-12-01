#include "AudioLoopRecorder.h"
#include <cmath>

namespace zapada
{
AudioLoopRecorder::AudioLoopRecorder (Session& s)
    : session (s)
{
    session.getEngine().getDeviceManager().deviceManager.addAudioCallback (this);
}

AudioLoopRecorder::~AudioLoopRecorder()
{
    session.getEngine().getDeviceManager().deviceManager.removeAudioCallback (this);
}

bool AudioLoopRecorder::start (int inputIndex, double startSeconds, double endSeconds)
{
    auto* dev = session.getEngine().getDeviceManager().deviceManager.getCurrentAudioDevice();

    if (dev == nullptr || dev->getActiveInputChannels().isZero() || endSeconds <= startSeconds)
        return false;

    // JUCE entrega solo los canales de entrada activos, uno atrás de otro: la entrada 0 = micrófono, la 1 = guitarra
    const int numActive = dev->getActiveInputChannels().countNumberOfSetBits();
    const int found = juce::jlimit (0, std::max (0, numActive - 1), inputIndex);

    state = State::idle;
    sampleRate = dev->getCurrentSampleRate();
    totalFrames = (int) std::llround ((endSeconds - startSeconds) * sampleRate);
    store.setSize (1, totalFrames, false, true, false);
    store.clear();
    written = 0;
    roundTrip = session.getRoundTripLatencySeconds();
    channel = found;
    startAt = startSeconds;
    state = State::waiting;
    return true;
}

void AudioLoopRecorder::cancel()
{
    state = State::idle;
}

juce::String AudioLoopRecorder::debugInfo() const
{
    return "callbacks " + juce::String (callbacks.load()) + " sinReloj " + juce::String (noClock.load()) + " sinCanal " + juce::String (noChannel.load())
           + " temprano " + juce::String (tooEarly.load()) + " bloqueEdit " + juce::String (lastBlockEdit.load(), 3) + " estado " + juce::String ((int) state.load());
}

bool AudioLoopRecorder::takeResult (juce::AudioBuffer<float>& out)
{
    if (state.load() != State::done)
        return false;

    out.makeCopyOf (store);
    state = State::idle;
    return true;
}

void AudioLoopRecorder::audioDeviceIOCallbackWithContext (const float* const* in, int numIn, float* const* out, int numOut,
                                                          int numSamples, const juce::AudioIODeviceCallbackContext&)
{
    // esta función no suena nada: solo escucha
    for (int ch = 0; ch < numOut; ++ch)
        if (out[ch] != nullptr)
            std::fill (out[ch], out[ch] + numSamples, 0.0f);

    ++callbacks;
    const auto st = state.load();

    if (st != State::waiting && st != State::capturing)
        return;

    const int ch = channel.load();

    if (ch >= numIn || in[ch] == nullptr)
    {
        ++noChannel;
        return;
    }

    int from = 0;

    if (st == State::waiting)
    {
        // dónde cae el comienzo de este bloque en el proyecto: la hora real de llegada pasada por el reloj del master,
        // menos lo que tarda el sonido en ir y volver por la interfaz
        double blockEdit = 0.0;

        if (! session.getTimelineAtWall (juce::Time::getMillisecondCounterHiRes() * 0.001, blockEdit))
        {
            ++noClock;
            return;
        }

        lastBlockEdit = blockEdit;

        const double firstSample = blockEdit - roundTrip;
        const int begin = (int) std::ceil ((startAt.load() - firstSample) * sampleRate);

        if (begin >= numSamples)
        {
            ++tooEarly;
            return;                                 // todavía no llegó el comienzo
        }

        from = std::max (0, begin);
        state = State::capturing;
    }

    const int w = written.load();
    const int n = std::min (numSamples - from, totalFrames - w);

    if (n > 0)
        store.copyFrom (0, w, in[ch] + from, n);

    written = w + std::max (0, n);

    if (written.load() >= totalFrames)
        state = State::done;
}
} // namespace zapada
