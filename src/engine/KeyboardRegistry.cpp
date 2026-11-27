#include "KeyboardRegistry.h"

namespace zapada
{
KeyboardRegistry::Resolution KeyboardRegistry::resolve (const juce::String& identifier,
                                                        const juce::String& name,
                                                        const std::set<juce::String>& inUse)
{
    // 1) identifier exacto
    if (identifier.isNotEmpty())
        for (auto& r : records)
            if (r->identifier == identifier && inUse.count (r->id) == 0)
                return { r.get(), false };

    // 2) mismo nombre, el primero que no esté conectado (así dos teclados iguales se reparten en orden)
    for (auto& r : records)
        if (r->name == name && inUse.count (r->id) == 0)
        {
            r->identifier = identifier;
            return { r.get(), false };
        }

    // 3) teclado nuevo
    auto r = std::make_unique<KeyboardRecord>();
    r->id = juce::Uuid().toString();
    r->identifier = identifier;
    r->name = name;
    r->colourIndex = (int) records.size();
    auto* raw = r.get();
    records.push_back (std::move (r));
    return { raw, true };
}

KeyboardRecord* KeyboardRegistry::findById (const juce::String& id)
{
    for (auto& r : records)
        if (r->id == id)
            return r.get();

    return nullptr;
}

void KeyboardRegistry::setInstrument (const juce::String& id, const juce::String& instrumentId)
{
    if (auto* r = findById (id))
        r->instrumentId = instrumentId;
}

juce::String KeyboardRegistry::toJson() const
{
    juce::Array<juce::var> list;

    for (auto& r : records)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("id", r->id);
        o->setProperty ("identifier", r->identifier);
        o->setProperty ("name", r->name);
        o->setProperty ("instrument", r->instrumentId);
        o->setProperty ("colour", r->colourIndex);
        list.add (juce::var (o));
    }

    auto* root = new juce::DynamicObject();
    root->setProperty ("version", 1);
    root->setProperty ("keyboards", list);
    return juce::JSON::toString (juce::var (root));
}

bool KeyboardRegistry::fromJson (const juce::String& text)
{
    auto parsed = juce::JSON::parse (text);
    auto* kb = parsed["keyboards"].getArray();

    if (kb == nullptr)
        return false;

    records.clear();

    for (auto& v : *kb)
    {
        auto r = std::make_unique<KeyboardRecord>();
        r->id = v["id"].toString();
        r->identifier = v["identifier"].toString();
        r->name = v["name"].toString();
        r->instrumentId = v["instrument"].toString();
        r->colourIndex = (int) v["colour"];

        if (r->id.isEmpty())
            r->id = juce::Uuid().toString();

        records.push_back (std::move (r));
    }

    return true;
}

bool KeyboardRegistry::loadFromFile (const juce::File& f)
{
    return f.existsAsFile() && fromJson (f.loadFileAsString());
}

bool KeyboardRegistry::saveToFile (const juce::File& f) const
{
    f.getParentDirectory().createDirectory();
    return f.replaceWithText (toJson());
}
} // namespace zapada
