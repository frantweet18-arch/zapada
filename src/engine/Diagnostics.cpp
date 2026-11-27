#include "Diagnostics.h"

namespace zapada
{
juce::String describeDevices (te::Engine& engine)
{
    juce::String s;
    auto& adm = engine.getDeviceManager().deviceManager;

    s << "Audio\n";

    if (auto* type = adm.getCurrentDeviceTypeObject())
    {
        s << "  Driver: " << type->getTypeName() << "\n";

        for (auto& n : type->getDeviceNames (true))
            s << "  Entrada: " << n << "\n";

        for (auto& n : type->getDeviceNames (false))
            s << "  Salida:  " << n << "\n";
    }

    s << "\nTeclados MIDI\n";
    int count = 0;

    for (auto& dev : engine.getDeviceManager().getMidiInDevices())
        if (dynamic_cast<te::PhysicalMidiInputDevice*> (dev.get()) != nullptr)
        {
            s << "  " << dev->getName() << "\n";
            ++count;
        }

    if (count == 0)
        s << "  (ninguno conectado)\n";

    return s;
}
} // namespace zapada
