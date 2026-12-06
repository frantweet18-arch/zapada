#include "KeyboardCard.h"
#include "engine/Text.h"
#include "InstrumentPicker.h"

namespace zapada
{
//==============================================================================
KeyboardCard::KeyboardCard (Session& s, juce::String id)
    : session (s), recordId (std::move (id))
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    refresh();
}

// Tres renglones que no se tocan: nombre del teclado, instrumento y pads.
juce::Rectangle<int> KeyboardCard::instrumentArea() const  { return { 14, 27, getWidth() - 28, juce::jmax (22, getHeight() - 27 - 26) }; }
juce::Rectangle<int> KeyboardCard::drumsArea() const       { return { 14, getHeight() - 25, getWidth() - 28, 18 }; }
juce::Rectangle<int> KeyboardCard::menuArea() const        { return { getWidth() - 36, 5, 28, 20 }; }

void KeyboardCard::refresh()
{
    auto& kb = session.getKeyboards();
    const ConnectedKeyboard* k = nullptr;

    for (auto& c : kb.getConnected())
        if (c.recordId == recordId)
            k = &c;

    if (k == nullptr)
        return;

    auto newName = k->name;
    juce::String newInstrument = "Piano", newDrums, newTarget;

    if (auto* t = kb.getActiveTrack (*k))
    {
        newInstrument = session.getTrackInstrumentLabel (*t);

        if (t->itemID != k->trackId)
            newTarget = u8"→ "_s + t->getName();
    }

    if (auto* rec = kb.getRecord (recordId))
    {
        colourIndex = rec->colourIndex;

        if (auto* info = session.getInstruments().find (rec->drumKitId))
            newDrums = "Pads: " + info->label;
    }

    const float newActivity = kb.getActivity (recordId);

    if (newName != name || newInstrument != instrument || newDrums != drums || newTarget != target
        || std::abs (newActivity - activity) > 0.01f)
    {
        name = newName;
        instrument = newInstrument;
        drums = newDrums;
        target = newTarget;
        activity = newActivity;
        repaint();
    }
}

void KeyboardCard::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (3.0f);
    const auto colour = keyboardColour (colourIndex);

    g.setColour (theme::panel);
    g.fillRoundedRectangle (r, 10.0f);

    // la luz de actividad le da un borde de su color
    g.setColour (colour.withAlpha (0.18f + 0.82f * activity));
    g.drawRoundedRectangle (r, 10.0f, 1.0f + 2.0f * activity);

    g.setColour (colour);
    g.fillRoundedRectangle (r.withWidth (6.0f), 3.0f);

    g.setColour (theme::dim);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (name, 14, 6, getWidth() - 56, 18, juce::Justification::centredLeft, true);

    auto ia = instrumentArea();

    if (hover == 1)
    {
        g.setColour (theme::panelHi);
        g.fillRoundedRectangle (ia.toFloat().expanded (4.0f, 0.0f), 6.0f);
    }

    // el nombre del instrumento usa la letra más grande que entra (y si no entra, termina en "…")
    g.setColour (juce::Colours::white);
    const auto textArea = ia.reduced (4, 0);
    float size = juce::jmin (21.0f, (float) ia.getHeight() - 4.0f);

    for (; size > 14.0f; size -= 1.0f)
    {
        juce::GlyphArrangement ga;
        ga.addLineOfText (juce::Font (juce::FontOptions (size, juce::Font::bold)), instrument, 0.0f, 0.0f);

        if (ga.getBoundingBox (0, -1, true).getWidth() <= (float) textArea.getWidth())
            break;
    }

    g.setFont (juce::FontOptions (size, juce::Font::bold));
    g.drawText (instrument, textArea, juce::Justification::centredLeft, true);

    auto da = drumsArea();
    g.setColour (hover == 2 ? theme::text : theme::dim);
    g.setFont (juce::FontOptions (12.5f));
    g.drawText (target.isNotEmpty() ? target : drums, da, juce::Justification::centredLeft, true);

    auto ma = menuArea().toFloat();
    g.setColour (hover == 3 ? theme::text : theme::dim);

    for (int i = 0; i < 3; ++i)
        g.fillEllipse (ma.getCentreX() - 9.0f + (float) i * 8.0f, ma.getCentreY() - 1.5f, 3.0f, 3.0f);
}

void KeyboardCard::resized() {}

void KeyboardCard::mouseMove (const juce::MouseEvent& e)
{
    const auto p = e.getPosition();
    const int h = menuArea().contains (p) ? 3 : drumsArea().contains (p) ? 2 : instrumentArea().contains (p) ? 1 : 0;

    if (h != hover)
    {
        hover = h;
        repaint();
    }
}

void KeyboardCard::mouseUp (const juce::MouseEvent& e)
{
    if (! e.mouseWasClicked())
        return;

    const auto p = e.getPosition();

    if (e.mods.isPopupMenu() || menuArea().contains (p))
    {
        if (onMenu)
            onMenu (e.getScreenPosition());
    }
    else if (drumsArea().contains (p))
    {
        if (onDrums)
            onDrums();
    }
    else if (onInstrument)
    {
        onInstrument();
    }
}

//==============================================================================
KeyboardStrip::KeyboardStrip (Session& s)
    : session (s)
{
    hint.setFont (juce::FontOptions (17.0f));
    hint.setJustificationType (juce::Justification::centredLeft);
    hint.setColour (juce::Label::textColourId, theme::dim);
    addAndMakeVisible (hint);
    viewport.setViewedComponent (&content, false);
    viewport.setScrollBarsShown (false, true, false, true);
    viewport.setScrollBarThickness (7);
    addAndMakeVisible (viewport);
    rebuild();
    startTimerHz (30);
}

KeyboardStrip::~KeyboardStrip()
{
    stopTimer();
}

void KeyboardStrip::timerCallback()
{
    for (auto* c : cards)
        c->refresh();
}

void KeyboardStrip::rebuild()
{
    cards.clear();

    for (auto& k : session.getKeyboards().getConnected())
    {
        auto* card = cards.add (new KeyboardCard (session, k.recordId));
        const auto id = k.recordId;
        card->onInstrument = [this, id] { pickInstrument (id, false); };
        card->onDrums = [this, id] { pickDrums (id); };
        card->onMenu = [this, id] (juce::Point<int>) { showMenu (id); };
        content.addAndMakeVisible (card);
    }

    hint.setVisible (cards.isEmpty());
    resized();
    repaint();
}

void KeyboardStrip::resized()
{
    hint.setBounds (getLocalBounds().reduced (12, 0));

    // Las tarjetas se reparten el ancho; si son muchas, se pueden deslizar de costado
    // (nunca se pisan ni quedan cortadas por la mitad).
    const int n = juce::jmax (1, cards.size());
    const int w = juce::jlimit (170, 300, getWidth() / n);
    const bool scrolls = w * cards.size() > getWidth();
    const int h = getHeight() - (scrolls ? 8 : 0);

    viewport.setBounds (getLocalBounds());
    content.setSize (w * cards.size(), h);

    int x = 0;

    for (auto* c : cards)
    {
        c->setBounds (x, 0, w, h);
        x += w;
    }
}

void KeyboardStrip::paint (juce::Graphics&) {}

void KeyboardStrip::pickInstrument (const juce::String& recordId, bool isNewKeyboard)
{
    auto& kb = session.getKeyboards();
    const auto* rec = kb.getRecord (recordId);

    if (rec == nullptr)
        return;

    juce::String current = rec->instrumentId;

    for (auto& k : kb.getConnected())
        if (k.recordId == recordId)
            if (auto* t = kb.getActiveTrack (k))
                current = session.getTrackInstrumentId (*t);

    const auto title = isNewKeyboard ? "Teclado nuevo: " + rec->name + u8" (¿qué querés tocar?)"_s
                                     : "Instrumento para " + rec->name;

    InstrumentPicker::show (title, session.getInstruments(), current,
                            [this, recordId] (const juce::String& id) { session.getKeyboards().setInstrument (recordId, id); });
}

void KeyboardStrip::pickDrums (const juce::String& recordId)
{
    auto& kb = session.getKeyboards();
    const auto* rec = kb.getRecord (recordId);

    if (rec == nullptr)
        return;

    InstrumentPicker::show (u8"Batería para los pads de "_s + rec->name, session.getInstruments(), rec->drumKitId,
                            [this, recordId] (const juce::String& id) { session.getKeyboards().setDrumKit (recordId, id); },
                            u8"Baterías"_s);
}

void KeyboardStrip::showMenu (const juce::String& recordId)
{
    juce::PopupMenu m;
    m.addItem (1, u8"Cambiar instrumento…"_s);
    m.addItem (2, u8"Cambiar la batería de los pads…"_s);
    m.addItem (3, u8"Los 16 instrumentos de los pads (PROG CHANGE)…"_s);
    m.addSeparator();
    m.addItem (4, "Tocar en una pista nueva con otro instrumento");

    juce::PopupMenu tracks;
    int id = 100;
    std::vector<te::EditItemID> ids;

    for (auto* t : session.getTracks())
        if (isMidiTrack (*t) && kindOf (*t) != TrackKind::drums)
        {
            tracks.addItem (id++, t->getName() + u8"  ·  "_s + session.getTrackInstrumentLabel (*t));
            ids.push_back (t->itemID);
        }

    m.addSubMenu (u8"Tocar y grabar en la pista…"_s, tracks);

    m.showMenuAsync ({}, [this, recordId, ids] (int result)
    {
        if (result == 1)       pickInstrument (recordId, false);
        else if (result == 2)  pickDrums (recordId);
        else if (result == 3)  editFavourites (recordId);
        else if (result == 4)
        {
            if (auto* t = session.addInstrumentTrack ("piano"))
            {
                session.routeKeyboardTo (recordId, *t);
                pickInstrument (recordId, false);
            }
        }
        else if (result >= 100 && result - 100 < (int) ids.size())
        {
            if (auto* t = session.findTrack (ids[(size_t) (result - 100)]))
                session.routeKeyboardTo (recordId, *t);
        }
    });
}

//==============================================================================
namespace
{
class FavouritesPanel : public juce::Component
{
public:
    FavouritesPanel (Session& s, juce::String id) : session (s), recordId (std::move (id))
    {
        title.setText (u8"Cada pad en modo PROG CHANGE (pads 1 a 16) elige uno de estos instrumentos. Tocá uno para cambiarlo."_s,
                       juce::dontSendNotification);
        title.setFont (juce::FontOptions (14.0f));
        title.setColour (juce::Label::textColourId, theme::dim);
        addAndMakeVisible (title);

        for (int i = 0; i < 16; ++i)
        {
            auto* b = buttons.add (new juce::TextButton());
            b->onClick = [this, i] { choose (i); };
            addAndMakeVisible (b);
        }

        refresh();
        setSize (700, 380);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (12);
        title.setBounds (r.removeFromTop (40));

        const int w = r.getWidth() / 4, h = r.getHeight() / 4;

        for (int i = 0; i < 16; ++i)
            buttons[i]->setBounds (r.getX() + (i % 4) * w, r.getY() + (i / 4) * h, w, h);

        for (auto* b : buttons)
            b->setBounds (b->getBounds().reduced (4));
    }

    void paint (juce::Graphics& g) override   { g.fillAll (theme::background); }

private:
    void refresh()
    {
        auto* rec = session.getKeyboards().getRecord (recordId);

        for (int i = 0; i < 16; ++i)
        {
            juce::String label = "?";

            if (rec != nullptr && i < rec->favourites.size())
                if (auto* info = session.getInstruments().find (rec->favourites[i]))
                    label = info->label;

            buttons[i]->setButtonText ("PC " + juce::String (i) + "\n" + label);
        }
    }

    void choose (int slot)
    {
        auto* rec = session.getKeyboards().getRecord (recordId);
        const auto current = rec != nullptr && slot < rec->favourites.size() ? rec->favourites[slot] : juce::String();

        InstrumentPicker::show ("Instrumento para PC " + juce::String (slot), session.getInstruments(), current,
                                [this, slot] (const juce::String& id)
                                {
                                    session.getKeyboards().setFavourite (recordId, slot, id);
                                    refresh();
                                });
    }

    Session& session;
    juce::String recordId;
    juce::Label title;
    juce::OwnedArray<juce::TextButton> buttons;
};
} // namespace

void KeyboardStrip::editFavourites (const juce::String& recordId)
{
    juce::DialogWindow::LaunchOptions o;
    o.dialogTitle = "Favoritos de los pads";
    o.dialogBackgroundColour = theme::background;
    o.content.setOwned (new FavouritesPanel (session, recordId));
    o.escapeKeyTriggersCloseButton = true;
    o.useNativeTitleBar = true;
    o.resizable = false;
    o.launchAsync();
}
} // namespace zapada
