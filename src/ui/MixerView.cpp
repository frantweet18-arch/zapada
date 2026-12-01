#include "MixerView.h"
#include "engine/Text.h"

namespace zapada
{
//==============================================================================
// EffectPanel
//==============================================================================
EffectPanel::EffectPanel (Session& s, te::Plugin::Ptr p, juce::String title, juce::String helpText)
    : session (s), plugin (p)
{
    juce::ignoreUnused (title);

    help.setText (helpText, juce::dontSendNotification);
    help.setColour (juce::Label::textColourId, theme::dim);
    help.setFont (juce::FontOptions (14.0f));
    addAndMakeVisible (help);

    enabled.setToggleState (plugin->isEnabled(), juce::dontSendNotification);
    enabled.onClick = [this] { plugin->setEnabled (enabled.getToggleState()); session.markDirty(); };
    addAndMakeVisible (enabled);

    int count = 0;

    for (auto* param : plugin->getAutomatableParameters())
    {
        if (count++ >= 8)
            break;

        Row row;
        row.param = param;
        row.label = std::make_unique<juce::Label> (juce::String(), param->getParameterName());
        row.slider = std::make_unique<juce::Slider> (juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
        row.slider->setRange (0.0, 1.0, 0.0);
        row.slider->setValue (param->getCurrentNormalisedValue(), juce::dontSendNotification);
        row.slider->setTextBoxStyle (juce::Slider::TextBoxRight, false, 90, 22);
        row.slider->textFromValueFunction = [pp = row.param] (double v)
        {
            return pp->valueToString (pp->getValueRange().getStart() + (float) v * (pp->getValueRange().getEnd() - pp->getValueRange().getStart()));
        };
        row.slider->updateText();
        row.slider->onValueChange = [this, sl = row.slider.get(), pp = row.param]
        {
            pp->setNormalisedParameter ((float) sl->getValue(), juce::sendNotificationSync);
            session.markDirty();
        };

        addAndMakeVisible (*row.label);
        addAndMakeVisible (*row.slider);
        rows.push_back (std::move (row));
    }

    setSize (460, 90 + (int) rows.size() * 34);
}

void EffectPanel::paint (juce::Graphics& g)
{
    g.fillAll (theme::background);
}

void EffectPanel::resized()
{
    auto r = getLocalBounds().reduced (14, 10);
    auto top = r.removeFromTop (28);
    enabled.setBounds (top.removeFromRight (100));
    help.setBounds (top);
    r.removeFromTop (8);

    for (auto& row : rows)
    {
        auto line = r.removeFromTop (34);
        row.label->setBounds (line.removeFromLeft (130));
        row.slider->setBounds (line);
    }
}

void EffectPanel::show (Session& s, const juce::String& ownerName, te::Plugin& plugin)
{
    const auto* info = effectInfoFor (plugin);
    auto* panel = new EffectPanel (s, &plugin, info != nullptr ? info->label : plugin.getName(), info != nullptr ? info->help : juce::String());

    juce::DialogWindow::LaunchOptions o;
    o.dialogTitle = (info != nullptr ? info->label : plugin.getName()) + u8" · "_s + ownerName;
    o.dialogBackgroundColour = theme::background;
    o.content.setOwned (panel);
    o.escapeKeyTriggersCloseButton = true;
    o.useNativeTitleBar = true;
    o.resizable = false;
    o.launchAsync();
}

//==============================================================================
// MixerStrip
//==============================================================================
MixerStrip::MixerStrip (Session& s, te::EditItemID id)
    : session (s), trackId (id)
{
    name.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    name.setJustificationType (juce::Justification::centred);
    instrument.setFont (juce::FontOptions (11.5f));
    instrument.setColour (juce::Label::textColourId, theme::dim);
    instrument.setJustificationType (juce::Justification::centred);

    if (isMaster())
    {
        name.setText ("Master", juce::dontSendNotification);
        reader.attach (session.getMasterMeter());
    }
    else if (auto* t = track())
    {
        name.setText (t->getName(), juce::dontSendNotification);
        instrument.setText (session.getTrackInstrumentLabel (*t), juce::dontSendNotification);
        colour = t->getColour().isTransparent() ? theme::accent : t->getColour().withAlpha (1.0f);
        reader.attach (t->getLevelMeterPlugin());
    }

    addAndMakeVisible (name);
    addAndMakeVisible (instrument);

    for (int i = 0; i < stripSlots; ++i)
    {
        inserts[i].setButtonText ("+ Efecto");
        inserts[i].onClick = [this, i] { insertClicked (i); };
        inserts[i].setVisible (! isMaster());
        addAndMakeVisible (inserts[i]);
    }

    auto knob = [this] (juce::Slider& sl, juce::Label& label)
    {
        sl.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        sl.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        label.setFont (juce::FontOptions (11.0f));
        label.setColour (juce::Label::textColourId, theme::dim);
        label.setJustificationType (juce::Justification::centred);
        sl.setVisible (! isMaster());
        label.setVisible (! isMaster());
        addAndMakeVisible (sl);
        addAndMakeVisible (label);
    };

    knob (reverb, reverbL);
    knob (delay, delayL);
    knob (pan, panL);
    reverb.setRange (0.0, 1.0, 0.0);
    delay.setRange (0.0, 1.0, 0.0);
    pan.setRange (-1.0, 1.0, 0.0);
    pan.setDoubleClickReturnValue (true, 0.0);
    reverb.setDoubleClickReturnValue (true, 0.0);
    delay.setDoubleClickReturnValue (true, 0.0);
    pan.setColour (juce::Slider::rotarySliderFillColourId, theme::warn);
    delay.setColour (juce::Slider::rotarySliderFillColourId, theme::good);

    reverb.onValueChange = [this] { if (auto* t = track()) session.setSend (*t, busReverb, (float) reverb.getValue()); };
    delay.onValueChange  = [this] { if (auto* t = track()) session.setSend (*t, busDelay, (float) delay.getValue()); };
    pan.onValueChange    = [this] { if (auto* t = track()) session.setPan (*t, (float) pan.getValue()); };

    fader.setSliderStyle (juce::Slider::LinearVertical);
    fader.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    fader.setRange (0.0, 1.0, 0.0);
    fader.setDoubleClickReturnValue (true, 0.74);
    fader.onValueChange = [this]
    {
        if (isMaster())
            session.setMasterVolume ((float) fader.getValue());
        else if (auto* t = track())
            session.setVolume (*t, (float) fader.getValue());
    };
    addAndMakeVisible (fader);
    addAndMakeVisible (meter);

    muteB.setClickingTogglesState (true);
    soloB.setClickingTogglesState (true);
    muteB.setColour (juce::TextButton::buttonOnColourId, theme::warn);
    soloB.setColour (juce::TextButton::buttonOnColourId, theme::good);
    muteB.onClick = [this] { if (auto* t = track()) { t->setMute (muteB.getToggleState()); session.markDirty(); } };
    soloB.onClick = [this] { if (auto* t = track()) { t->setSolo (soloB.getToggleState()); session.markDirty(); } };
    muteB.setVisible (! isMaster());
    soloB.setVisible (! isMaster());
    addAndMakeVisible (muteB);
    addAndMakeVisible (soloB);

    refresh();
}

te::AudioTrack* MixerStrip::track() const   { return isMaster() ? nullptr : session.findTrack (trackId); }

void MixerStrip::refresh()
{
    float l, r;
    reader.read (l, r);
    meter.setLevelDb (l, r);

    if (! fader.isMouseButtonDown())
        fader.setValue (isMaster() ? session.getMasterVolume() : track() != nullptr ? session.getVolume (*track()) : 0.74f,
                        juce::dontSendNotification);

    if (auto* t = track())
    {
        if (! reverb.isMouseButtonDown()) reverb.setValue (session.getSend (*t, busReverb), juce::dontSendNotification);
        if (! delay.isMouseButtonDown())  delay.setValue (session.getSend (*t, busDelay), juce::dontSendNotification);
        if (! pan.isMouseButtonDown())    pan.setValue (session.getPan (*t), juce::dontSendNotification);

        muteB.setToggleState (t->isMuted (false), juce::dontSendNotification);
        soloB.setToggleState (t->isSolo (false), juce::dontSendNotification);

        const auto fx = getInserts (*t);

        for (int i = 0; i < stripSlots; ++i)
        {
            const bool used = i < (int) fx.size();
            const auto* info = used ? effectInfoFor (*fx[(size_t) i]) : nullptr;
            const auto text = used ? (info != nullptr ? info->label : fx[(size_t) i]->getName()) : juce::String ("+ Efecto");

            if (inserts[i].getButtonText() != text)
                inserts[i].setButtonText (text);

            inserts[i].setToggleState (used && fx[(size_t) i]->isEnabled(), juce::dontSendNotification);
        }
    }
}

void MixerStrip::insertClicked (int slot)
{
    auto* t = track();

    if (t == nullptr)
        return;

    const auto fx = getInserts (*t);
    const auto id = t->itemID;

    if (slot < (int) fx.size())
    {
        te::Plugin::Ptr p = fx[(size_t) slot];
        Session* sp = &session;
        juce::PopupMenu m;
        m.addItem (1, "Abrir controles");
        m.addItem (2, p->isEnabled() ? "Desactivar" : "Activar");
        m.addItem (3, "Quitar");
        m.showMenuAsync ({}, [sp, id, p] (int r)
        {
            auto* tt = sp->findTrack (id);

            if (tt == nullptr)
                return;

            if (r == 1)       EffectPanel::show (*sp, tt->getName(), *p);
            else if (r == 2)  p->setEnabled (! p->isEnabled());
            else if (r == 3)  sp->removeInsert (*tt, *p);
        });
        return;
    }

    Session* sp2 = &session;
    juce::PopupMenu m;
    m.addSectionHeader ("Agregar efecto");
    int i = 1;

    for (auto& e : getEffectCatalog())
        m.addItem (i++, e.label + u8"  ·  "_s + e.help);

    m.showMenuAsync ({}, [sp2, id] (int r)
    {
        auto* tt = sp2->findTrack (id);
        const auto& list = getEffectCatalog();

        if (tt != nullptr && r >= 1 && r <= (int) list.size())
            if (auto* p = sp2->addInsert (*tt, list[(size_t) (r - 1)].id))
                EffectPanel::show (*sp2, tt->getName(), *p);
    });
}

void MixerStrip::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (3.0f);
    g.setColour (theme::panel);
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (isMaster() ? theme::text : colour);
    g.fillRoundedRectangle (r.removeFromTop (5.0f), 2.0f);
}

void MixerStrip::resized()
{
    auto r = getLocalBounds().reduced (8, 10);
    name.setBounds (r.removeFromTop (22));
    instrument.setBounds (r.removeFromTop (16));
    r.removeFromTop (6);

    if (! isMaster())
    {
        for (auto& b : inserts)
        {
            b.setBounds (r.removeFromTop (24));
            r.removeFromTop (3);
        }

        r.removeFromTop (6);

        auto knobs = r.removeFromTop (46);
        const int kw = knobs.getWidth() / 3;
        reverb.setBounds (knobs.removeFromLeft (kw).reduced (1));
        delay.setBounds (knobs.removeFromLeft (kw).reduced (1));
        pan.setBounds (knobs.reduced (1));

        auto labels = r.removeFromTop (14);
        reverbL.setBounds (labels.removeFromLeft (kw));
        delayL.setBounds (labels.removeFromLeft (kw));
        panL.setBounds (labels);
        r.removeFromTop (6);

        auto buttons = r.removeFromBottom (26);
        muteB.setBounds (buttons.removeFromLeft (buttons.getWidth() / 2).reduced (2, 0));
        soloB.setBounds (buttons.reduced (2, 0));
        r.removeFromBottom (6);
    }

    auto fm = r;
    meter.setBounds (fm.removeFromRight (18).reduced (0, 4));
    fader.setBounds (fm.reduced (4, 4));
}

//==============================================================================
// MixerView
//==============================================================================
MixerView::MixerView (Session& s)
    : session (s)
{
    viewport.setViewedComponent (&content, false);
    viewport.setScrollBarsShown (false, true);
    addAndMakeVisible (viewport);
    rebuild();
}

void MixerView::rebuild()
{
    strips.clear();
    master.reset();

    for (auto* t : session.getTracks())
    {
        strips.add (new MixerStrip (session, t->itemID));
        content.addAndMakeVisible (strips.getLast());
    }

    master = std::make_unique<MixerStrip> (session, te::EditItemID());
    addAndMakeVisible (master.get());
    resized();
}

void MixerView::refresh()
{
    for (auto* s : strips)
        s->refresh();

    if (master != nullptr)
        master->refresh();
}

void MixerView::resized()
{
    auto r = getLocalBounds();

    if (master != nullptr)
        master->setBounds (r.removeFromRight (MixerStrip::stripWidth + 6).reduced (2, 6));

    viewport.setBounds (r);
    const int h = std::max (300, r.getHeight() - 14);
    content.setSize (std::max (r.getWidth(), strips.size() * MixerStrip::stripWidth + 8), h);

    int x = 4;

    for (auto* s : strips)
    {
        s->setBounds (x, 6, MixerStrip::stripWidth - 2, h - 12);
        x += MixerStrip::stripWidth;
    }
}
} // namespace zapada
