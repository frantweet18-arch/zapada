#include "LiveSynthPlugin.h"

namespace zapada
{
//==============================================================================
juce::File getBundledResourcesFolder()
{
    static const juce::File folder = []
    {
        const auto marker = "zapada-content.txt";
        const auto app = juce::File::getSpecialLocation (juce::File::currentApplicationFile);
        const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile);

        const juce::File candidates[] =
        {
            app.getChildFile ("Contents/Resources"),                    // macOS (.app)
            exe.getParentDirectory().getChildFile ("resources"),        // Windows / Linux
            app.getParentDirectory().getChildFile ("resources"),
        };

        for (auto& f : candidates)
            if (f.getChildFile (marker).existsAsFile())
                return f;

       #ifdef ZAPADA_RESOURCES_DIR
        // al desarrollar y en los tests: el contenido queda en la carpeta de compilación
        if (juce::File (ZAPADA_RESOURCES_DIR).getChildFile (marker).existsAsFile())
            return juce::File (ZAPADA_RESOURCES_DIR);
       #endif

        return candidates[0].isDirectory() ? candidates[0] : candidates[1];
    }();

    return folder;
}

juce::String toPortablePath (const juce::File& f)
{
    const auto res = getBundledResourcesFolder();

    if (res != juce::File() && f.isAChildOf (res))
        return "@app/" + f.getRelativePathFrom (res).replaceCharacter ('\\', '/');

    return f.getFullPathName();
}

juce::File fromPortablePath (const juce::String& s)
{
    if (s.startsWith ("@app/"))
        return getBundledResourcesFolder().getChildFile (s.substring (5));

    if (s.isEmpty())
        return {};

    juce::File f (s);

    if (f.existsAsFile())
        return f;

    // Proyectos viejos guardaban la ruta completa de la app (por ejemplo, abierta desde el .dmg).
    // Si el archivo era uno de los que vienen con la app, se busca en la app de ahora.
    const auto norm = s.replaceCharacter ('\\', '/');

    for (auto tag : { "/Contents/Resources/", "/resources/" })
    {
        const int i = norm.lastIndexOf (tag);

        if (i >= 0)
        {
            auto candidate = getBundledResourcesFolder().getChildFile (norm.substring (i + (int) std::strlen (tag)));

            if (candidate.existsAsFile())
                return candidate;
        }
    }

    auto byName = getBundledResourcesFolder().getChildFile (f.getFileName());
    return byName.existsAsFile() ? byName : f;
}

//==============================================================================
LiveSynthPlugin::LiveSynthPlugin (te::PluginCreationInfo info)
    : te::Plugin (info)
{
    brightness.referTo (state, "zapadaBright", getUndoManager(), 0.0f);
}

LiveSynthPlugin::~LiveSynthPlugin() = default;

te::Plugin::BusLayout LiveSynthPlugin::getBusses() const
{
    return BusLayout::singleStereoInOut();
}

void LiveSynthPlugin::setBrightness (float b)
{
    brightness = juce::jlimit (0.0f, 1.0f, b);
}

void LiveSynthPlugin::initialise (const te::PluginInitialisationInfo& info)
{
    const juce::ScopedLock sl (lock);
    sampleRate = info.sampleRate > 0.0 ? info.sampleRate : 48000.0;
    maxBlock = juce::jmax (256, info.blockSizeSamples);
    scratchL.calloc ((size_t) maxBlock);
    scratchR.calloc ((size_t) maxBlock);
    toneFor = -1.0f;
    prepareVoices (sampleRate, maxBlock);
}

void LiveSynthPlugin::deinitialise()
{
    const juce::ScopedLock sl (lock);
    allSoundOff();
    releaseVoices();
}

void LiveSynthPlugin::pushLiveMidi (const juce::MidiMessage& m)
{
    const int n = m.getRawDataSize();

    if (n < 1 || n > 3)
        return;

    // pueden escribir el hilo MIDI y la interfaz (vista previa) a la vez
    const juce::SpinLock::ScopedLockType sl (writeLock);
    int start1, size1, start2, size2;
    liveFifo.prepareToWrite (1, start1, size1, start2, size2);

    if (size1 > 0)
    {
        auto& r = liveBuffer[start1];
        r.size = (juce::uint8) n;
        std::memcpy (r.bytes, m.getRawData(), (size_t) n);
        liveFifo.finishedWrite (1);
        ++liveReceived;
    }
}

bool LiveSynthPlugin::getTimelineTimeFor (double wallSeconds, double outputLatencySeconds, double& editSeconds) const
{
    if (! clockPlaying.load())
        return false;

    const double w = clockWall.load();

    if (juce::Time::getMillisecondCounterHiRes() * 0.001 - w > 0.5)    // el audio no corre
        return false;

    editSeconds = clockEdit.load() + (wallSeconds - w) - outputLatencySeconds;
    return true;
}

void LiveSynthPlugin::updateTone()
{
    const float b = brightness.get();

    if (std::abs (b - toneFor) < 0.001f)
        return;

    toneFor = b;

    // realce de agudos (estante en 3,2 kHz) y algo de presencia en 5 kHz: el "piano de rock"
    const auto shelf = juce::dsp::IIR::Coefficients<float>::makeHighShelf (sampleRate, 3200.0, 0.7f,
                                                                           juce::Decibels::decibelsToGain (8.0f * b));
    const auto presence = juce::dsp::IIR::Coefficients<float>::makePeakFilter (sampleRate, 5200.0, 1.1f,
                                                                               juce::Decibels::decibelsToGain (3.0f * b));
    shelfL.coefficients = shelf;
    shelfR.coefficients = shelf;
    presenceL.coefficients = presence;
    presenceR.coefficients = presence;
}

void LiveSynthPlugin::renderChunked (juce::AudioBuffer<float>& dest, int destStart, int count)
{
    while (count > 0)
    {
        const int n = juce::jmin (count, maxBlock);
        renderVoices (scratchL.get(), scratchR.get(), n);

        if (toneFor > 0.001f)
        {
            for (int i = 0; i < n; ++i)
            {
                scratchL[i] = presenceL.processSample (shelfL.processSample (scratchL[i]));
                scratchR[i] = presenceR.processSample (shelfR.processSample (scratchR[i]));
            }
        }

        if (dest.getNumChannels() >= 1)
            dest.copyFrom (0, destStart, scratchL.get(), n);

        if (dest.getNumChannels() >= 2)
            dest.copyFrom (1, destStart, scratchR.get(), n);

        destStart += n;
        count -= n;
    }
}

void LiveSynthPlugin::applyToBuffer (const te::PluginRenderContext& fc)
{
    if (fc.destBuffer == nullptr)
        return;

    const juce::ScopedLock sl (lock);

    clockPlaying = fc.isPlaying && ! fc.isRendering;

    if (clockPlaying.load())
    {
        clockWall = juce::Time::getMillisecondCounterHiRes() * 0.001;
        clockEdit = fc.editTime.getStart().inSeconds();
    }

    const int numSamples = fc.bufferNumSamples;
    auto& dest = *fc.destBuffer;

    for (int ch = 0; ch < dest.getNumChannels(); ++ch)
        dest.clear (ch, fc.bufferStartSample, numSamples);

    if (numSamples <= 0 || scratchL == nullptr)
        return;

    ++blocksRendered;

    // lo que se toca en vivo entra al principio del bloque (aunque todavía no haya sonido cargado,
    // así no se acumula)
    {
        const bool ready = hasInstrument();
        int start1, size1, start2, size2;
        liveFifo.prepareToRead (liveFifo.getNumReady(), start1, size1, start2, size2);

        auto drain = [this, ready] (int start, int n)
        {
            for (int i = start; i < start + n; ++i)
            {
                if (ready)
                    handleMidi (juce::MidiMessage (liveBuffer[i].bytes, liveBuffer[i].size, 0.0));

                ++livePlayed;
            }
        };

        drain (start1, size1);
        drain (start2, size2);
        liveFifo.finishedRead (size1 + size2);
    }

    if (! hasInstrument())
        return;

    updateTone();

    int pos = 0;

    if (fc.bufferForMidiMessages != nullptr)
    {
        if (fc.bufferForMidiMessages->isAllNotesOff)
            allSoundOff();

        for (auto& m : *fc.bufferForMidiMessages)
        {
            const int at = juce::jlimit (pos, numSamples, juce::roundToInt (m.getTimeStamp() * sampleRate));

            renderChunked (dest, fc.bufferStartSample + pos, at - pos);
            pos = at;
            handleMidi (m);
        }
    }

    renderChunked (dest, fc.bufferStartSample + pos, numSamples - pos);

    const float peak = dest.getMagnitude (fc.bufferStartSample, numSamples);
    recentPeak = juce::jmax (peak, recentPeak.load() * 0.9f);
}
} // namespace zapada
