#include "EffectsView.h"
#include <cstdint>

namespace zapada
{
namespace
{
constexpr int boxW = 188, boxH = 184, gapW = 38, listW = 230;

juce::Colour trackColourOf (te::AudioTrack* t)
{
    return t == nullptr || t->getColour().getAlpha() == 0 ? theme::text : t->getColour().withAlpha (1.0f);
}
} // namespace

//==============================================================================
// Lista de destinos: Master y cada pista
//==============================================================================
class EffectsView::TargetList : public juce::Component
{
public:
    TargetList (Session& s, EffectsView& o) : session (s), owner (o) {}

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::background);
        int y = 8;
        paintRow (g, y, "Master", session.getChainInserts (nullptr).size(), theme::text, ! owner.selected.isValid());

        for (auto* t : session.getTracks())
        {
            y += rowH;
            paintRow (g, y, t->getName(), session.getChainInserts (t).size(), trackColourOf (t), owner.selected == t->itemID);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int idx = (e.y - 8) / rowH;

        if (idx == 0)
        {
            owner.select ({});
            return;
        }

        auto tracks = session.getTracks();

        if (idx >= 1 && idx <= (int) tracks.size())
            owner.select (tracks[(size_t) (idx - 1)]->itemID);
    }

    int getContentHeight() const   { return 16 + rowH * ((int) session.getTracks().size() + 1); }

private:
    static constexpr int rowH = 50;

    void paintRow (juce::Graphics& g, int y, const juce::String& name, size_t count, juce::Colour colour, bool selected)
    {
        auto r = juce::Rectangle<float> (8.0f, (float) y, (float) getWidth() - 16.0f, (float) rowH - 6.0f);
        g.setColour (selected ? theme::panelHi : theme::panel);
        g.fillRoundedRectangle (r, 8.0f);

        if (selected)
        {
            g.setColour (theme::accent);
            g.drawRoundedRectangle (r, 8.0f, 1.5f);
        }

        g.setColour (colour);
        g.fillRoundedRectangle (r.withWidth (6.0f), 3.0f);
        g.setColour (juce::Colours::white);
        g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        g.drawText (name, (int) r.getX() + 16, (int) r.getY() + 4, getWidth() - 56, 20, juce::Justification::centredLeft, true);
        g.setColour (theme::dim);
        g.setFont (juce::FontOptions (12.5f));
        g.drawText (count == 0 ? juce::String (u8"sin efectos"_s) : juce::String ((int) count) + (count == 1 ? " efecto" : " efectos"),
                    (int) r.getX() + 16, (int) r.getY() + 24, getWidth() - 56, 16, juce::Justification::centredLeft);
    }

    Session& session;
    EffectsView& owner;
};

//==============================================================================
// Un efecto en la cadena
//==============================================================================
class EffectsView::FxBox : public juce::Component
{
public:
    FxBox (Session& s, EffectsView& o, te::EditItemID trackId, te::Plugin::Ptr p, int pos, int count)
        : session (s), owner (o), track (trackId), plugin (p), position (pos), total (count)
    {
        const auto* info = effectInfoFor (*plugin);
        name = info != nullptr ? info->label : plugin->getName();
        help = info != nullptr ? info->help : juce::String();

        enabled.setClickingTogglesState (true);
        enabled.setToggleState (plugin->isEnabled(), juce::dontSendNotification);
        enabled.onClick = [this] { plugin->setEnabled (enabled.getToggleState()); session.markDirty(); };
        addAndMakeVisible (enabled);

        int n = 0;

        for (auto* param : plugin->getAutomatableParameters())
        {
            if (n >= 3)
                break;

            Knob k;
            k.param = param;
            k.slider = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox);
            k.slider->setRange (0.0, 1.0, 0.0);
            k.slider->setValue (param->getCurrentNormalisedValue(), juce::dontSendNotification);
            k.slider->onValueChange = [this, sl = k.slider.get(), pp = k.param]
            {
                pp->setNormalisedParameter ((float) sl->getValue(), juce::sendNotificationSync);
                session.markDirty();
            };
            k.label = std::make_unique<juce::Label> (juce::String(), param->getParameterName());
            k.label->setFont (juce::FontOptions (10.5f));
            k.label->setJustificationType (juce::Justification::centred);
            k.label->setColour (juce::Label::textColourId, theme::dim);
            addAndMakeVisible (*k.slider);
            addAndMakeVisible (*k.label);
            knobs.push_back (std::move (k));
            ++n;
        }

        left.onClick = [this] { move (-1); };
        right.onClick = [this] { move (1); };
        left.setEnabled (position > 0);
        right.setEnabled (position < total - 1);
        left.setTooltip ("Mover antes");
        right.setTooltip (u8"Mover después"_s);
        open.onClick = [this] { EffectPanel::show (session, ownerName(), *plugin); };
        remove.onClick = [this]
        {
            auto* sp = &session;
            auto* ow = &owner;
            auto id = track;
            te::Plugin::Ptr p = plugin;
            juce::MessageManager::callAsync ([sp, ow, id, p]
            {
                sp->removeChainInsert (id.isValid() ? sp->findTrack (id) : nullptr, *p);
                ow->rebuild();
            });
        };
        remove.setTooltip ("Quitar el efecto");
        automate.onClick = [this] { automateMenu(); };
        automate.setTooltip (u8"Dibujar una curva para un parámetro de este efecto"_s);
        automate.setEnabled (track.isValid());

        for (auto* b : { &left, &right, &open, &remove, &automate })
            addAndMakeVisible (b);

        setSize (boxW, boxH);
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (2.0f);
        const bool on = plugin->isEnabled();
        g.setColour (theme::panel);
        g.fillRoundedRectangle (r, 10.0f);
        g.setColour (on ? theme::accent.withAlpha (0.8f) : theme::line);
        g.drawRoundedRectangle (r, 10.0f, 1.5f);

        g.setColour (on ? juce::Colours::white : theme::dim);
        g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        g.drawText (name, 12, 8, boxW - 70, 20, juce::Justification::centredLeft, true);
        g.setColour (theme::dim);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText (help, 12, 28, boxW - 22, 14, juce::Justification::centredLeft, true);
    }

    void resized() override
    {
        enabled.setBounds (boxW - 54, 8, 44, 22);

        const int kw = (boxW - 16) / 3;

        for (size_t i = 0; i < knobs.size(); ++i)
        {
            knobs[i].slider->setBounds (8 + (int) i * kw + 4, 48, kw - 8, 48);
            knobs[i].label->setBounds (8 + (int) i * kw, 98, kw, 14);
        }

        auto row = juce::Rectangle<int> (10, 122, boxW - 20, 24);
        left.setBounds (row.removeFromLeft (30));
        row.removeFromLeft (4);
        right.setBounds (row.removeFromLeft (30));
        row.removeFromLeft (4);
        remove.setBounds (row.removeFromRight (30));
        row.removeFromRight (4);
        open.setBounds (row);
        automate.setBounds (10, 152, boxW - 20, 24);
    }

private:
    struct Knob
    {
        te::AutomatableParameter::Ptr param;
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::Label> label;
    };

    juce::String ownerName() const
    {
        if (auto* t = track.isValid() ? session.findTrack (track) : nullptr)
            return t->getName();

        return "Master";
    }

    void move (int delta)
    {
        auto* sp = &session;
        auto* ow = &owner;
        auto id = track;
        te::Plugin::Ptr p = plugin;
        const int target = position + delta;

        juce::MessageManager::callAsync ([sp, ow, id, p, target]
        {
            sp->moveInsert (id.isValid() ? sp->findTrack (id) : nullptr, *p, target);
            ow->rebuild();
        });
    }

    void automateMenu()
    {
        juce::PopupMenu m;
        m.addSectionHeader (u8"Curva de automatización para…"_s);
        int i = 0;

        for (auto* param : plugin->getAutomatableParameters())
            m.addItem (1000 + i++, param->getParameterName());

        auto* ow = &owner;
        auto id = track;
        te::Plugin::Ptr p = plugin;
        Session* sp = &session;

        m.showMenuAsync ({}, [ow, id, p, sp] (int r)
        {
            if (r >= 1000)
                if (auto* t = sp->findTrack (id))
                    if (ow->onAutomate)
                        ow->onAutomate (*t, *p, r - 1000);
        });
    }

    Session& session;
    EffectsView& owner;
    te::EditItemID track;
    te::Plugin::Ptr plugin;
    int position = 0, total = 1;
    juce::String name, help;
    juce::TextButton enabled { "ON" }, left { "<" }, right { ">" }, open { "Controles" }, remove { "X" }, automate { "Automatizar" };
    std::vector<Knob> knobs;
};

//==============================================================================
// La cadena completa
//==============================================================================
class EffectsView::ChainPanel : public juce::Component
{
public:
    ChainPanel (Session& s, EffectsView& o, te::EditItemID id)
        : session (s), owner (o), track (id)
    {
        auto* t = track.isValid() ? session.findTrack (track) : nullptr;
        auto inserts = session.getChainInserts (t);
        const int n = (int) inserts.size();
        int x = 14;
        inputX = x;
        x += 120 + 8;

        for (int i = 0; i <= n; ++i)
        {
            auto* plus = addButton.add (new juce::TextButton ("+"));
            plus->setBounds (x, 70, 30, 30);
            plus->setTooltip ("Agregar un efecto acá");
            plus->onClick = [this, i] { addMenu (i); };
            addAndMakeVisible (plus);
            x += 30 + 8;

            if (i < n)
            {
                auto* box = boxes.add (new FxBox (session, owner, track, inserts[(size_t) i], i, n));
                box->setTopLeftPosition (x, 14);
                addAndMakeVisible (box);
                x += boxW + 8;
            }
        }

        outputX = x;
        setSize (x + 140, boxH + 30);
    }

    void paint (juce::Graphics& g) override
    {
        auto* t = track.isValid() ? session.findTrack (track) : nullptr;
        const auto colour = trackColourOf (t);

        // entrada
        paintEnd (g, inputX, track.isValid() ? (t != nullptr && kindOf (*t) == TrackKind::audio ? juce::String ("Entrada de audio")
                                                                                                    : juce::String ("Instrumento"))
                                             : juce::String ("Mezcla de todas las pistas"), colour);
        // salida
        paintEnd (g, outputX, track.isValid() ? juce::String (u8"Volumen y paneo → mezcla"_s) : juce::String ("Salida"), colour);

        // cable
        g.setColour (theme::line.brighter (0.3f));
        g.fillRect (inputX + 120, 84, outputX - inputX - 120, 3);
    }

    void addMenu (int position)
    {
        juce::PopupMenu m;
        m.addSectionHeader ("Agregar efecto");

        for (auto& e : getEffectCatalog())
            m.addItem ((int) (&e - getEffectCatalog().data()) + 1, e.label + "  ·  " + e.help);

        auto* sp = &session;
        auto* ow = &owner;
        auto id = track;

        m.showMenuAsync ({}, [sp, ow, id, position] (int r)
        {
            const auto& list = getEffectCatalog();

            if (r >= 1 && r <= (int) list.size())
            {
                sp->addInsertAt (id.isValid() ? sp->findTrack (id) : nullptr, list[(size_t) (r - 1)].id, position);
                ow->rebuild();
            }
        });
    }

private:
    void paintEnd (juce::Graphics& g, int x, const juce::String& text, juce::Colour colour)
    {
        auto r = juce::Rectangle<float> ((float) x, 54.0f, 120.0f, 62.0f);
        g.setColour (theme::panelHi);
        g.fillRoundedRectangle (r, 10.0f);
        g.setColour (colour);
        g.fillRoundedRectangle (r.withWidth (5.0f), 2.0f);
        g.setColour (juce::Colours::white);
        g.setFont (juce::FontOptions (13.5f, juce::Font::bold));
        g.drawFittedText (text, r.toNearestInt().reduced (12, 6), juce::Justification::centredLeft, 3);
    }

    Session& session;
    EffectsView& owner;
    te::EditItemID track;
    int inputX = 0, outputX = 0;
    juce::OwnedArray<juce::TextButton> addButton;
    juce::OwnedArray<FxBox> boxes;
};

//==============================================================================
EffectsView::EffectsView (Session& s)
    : session (s)
{
    targets = std::make_unique<TargetList> (s, *this);
    addAndMakeVisible (*targets);
    addAndMakeVisible (viewport);
    viewport.setScrollBarsShown (false, true);

    hint.setFont (juce::FontOptions (13.5f));
    hint.setColour (juce::Label::textColourId, theme::dim);
    hint.setText (u8"Poné los efectos que quieras, en el orden que quieras: «+» agrega en ese lugar, «<» y «>» los mueven. "_s
                  u8"«Automatizar» dibuja una curva que mueve el parámetro a lo largo de la canción."_s,
                  juce::dontSendNotification);
    addAndMakeVisible (hint);
    rebuild();
}

EffectsView::~EffectsView() = default;

void EffectsView::select (te::EditItemID id)
{
    selected = id;
    rebuild();
    targets->repaint();
}

juce::String EffectsView::signature() const
{
    juce::String sig = selected.isValid() ? juce::String ((juce::int64) selected.getRawID()) : juce::String ("M");

    for (auto* t : session.getTracks())
    {
        sig << "|" << (juce::int64) t->itemID.getRawID() << t->getName();

        for (auto* p : session.getChainInserts (t))
            sig << "," << (juce::int64) (uintptr_t) p << (int) p->isEnabled();
    }

    for (auto* p : session.getChainInserts (nullptr))
        sig << ",M" << (juce::int64) (uintptr_t) p << (int) p->isEnabled();

    return sig;
}

void EffectsView::changed()
{
    rebuild();
}

void EffectsView::rebuild()
{
    // si la pista elegida ya no existe, vuelve al master
    if (selected.isValid() && session.findTrack (selected) == nullptr)
        selected = {};

    chain = std::make_unique<ChainPanel> (session, *this, selected);
    viewport.setViewedComponent (chain.get(), false);
    lastSignature = signature();
    resized();
    targets->repaint();
}

void EffectsView::releaseEdit()
{
    viewport.setViewedComponent (nullptr, false);
    chain.reset();
    selected = {};
    lastSignature = {};
}

void EffectsView::refresh()
{
    if (signature() != lastSignature)
        rebuild();
}

void EffectsView::resized()
{
    auto r = getLocalBounds();
    auto left = r.removeFromLeft (listW);
    targets->setBounds (left.getX(), left.getY(), left.getWidth(), std::max (left.getHeight(), targets->getContentHeight()));
    hint.setBounds (r.removeFromTop (44).reduced (14, 6));
    viewport.setBounds (r.removeFromTop (boxH + 50));

    if (chain != nullptr)
        chain->setSize (std::max (chain->getWidth(), 10), boxH + 30);
}
} // namespace zapada
