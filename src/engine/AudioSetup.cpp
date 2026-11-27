#include "AudioSetup.h"

namespace zapada
{
int AudioSetup::findPreferredDevice (const juce::StringArray& names)
{
    for (int i = 0; i < names.size(); ++i)
        if (names[i].containsIgnoreCase ("UMC") || names[i].containsIgnoreCase ("USB Audio CODEC"))
            return i;

    return -1;
}

juce::String AudioSetup::apply (te::Engine& engine, LatencyMode mode)
{
    auto& adm = engine.getDeviceManager().deviceManager;
    auto setup = adm.getAudioDeviceSetup();

    if (auto* type = adm.getCurrentDeviceTypeObject())
    {
        const auto outs = type->getDeviceNames (false);
        const auto ins  = type->getDeviceNames (true);

        const int o = findPreferredDevice (outs);
        const int i = findPreferredDevice (ins);

        if (o >= 0) setup.outputDeviceName = outs[o];
        if (i >= 0) setup.inputDeviceName = ins[i];
    }

    setup.sampleRate = 48000.0;
    setup.bufferSize = (int) mode;
    setup.useDefaultInputChannels = true;
    setup.useDefaultOutputChannels = true;

    const auto error = adm.setAudioDeviceSetup (setup, true);

    if (error.isNotEmpty())
        DBG ("AudioSetup: " << error);

    return describeCurrentDevice (engine);
}

juce::String AudioSetup::describeCurrentDevice (te::Engine& engine)
{
    auto& adm = engine.getDeviceManager().deviceManager;

    if (auto* dev = adm.getCurrentAudioDevice())
        return dev->getName() + "  |  " + juce::String (dev->getCurrentSampleRate(), 0) + " Hz  |  "
               + juce::String (dev->getCurrentBufferSizeSamples()) + " muestras  |  "
               + juce::String (dev->getInputLatencyInSamples() + dev->getOutputLatencyInSamples()) + " muestras de latencia";

    return "Sin dispositivo de audio";
}
} // namespace zapada
