#pragma once

#include "Widgets.h"

namespace zapada
{
/** Ventana con los controles de un efecto (los parámetros principales como deslizadores). */
class EffectPanel : public juce::Component
{
public:
    EffectPanel (Session&, te::Plugin::Ptr, juce::String title, juce::String help);
    static void show (Session&, const juce::String& ownerName, te::Plugin&);

    void resized() override;
    void paint (juce::Graphics&) override;

private:
    struct Row
    {
        te::AutomatableParameter::Ptr param;
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<juce::Slider> slider;
    };

    Session& session;
    te::Plugin::Ptr plugin;
    juce::Label help;
    juce::ToggleButton enabled { "Activado" };
    std::vector<Row> rows;
};

/** Una pista en el mezclador: efectos, envíos, paneo, volumen, medidor, silenciar y solo. */
class MixerStrip : public juce::Component
{
public:
    MixerStrip (Session&, te::EditItemID trackId);   // trackId inválido = master

    te::EditItemID getTrackId() const noexcept   { return trackId; }
    bool isMaster() const noexcept               { return ! trackId.isValid(); }
    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int stripWidth = 118;

private:
    te::AudioTrack* track() const;
    void insertClicked (int slot);

    Session& session;
    te::EditItemID trackId;
    juce::Label name, instrument;
    static constexpr int stripSlots = 4;
    juce::TextButton inserts[stripSlots];
    juce::Slider reverb, delay, pan, fader;
    juce::Label reverbL { {}, "Reverb" }, delayL { {}, "Eco" }, panL { {}, "Pan" };
    juce::TextButton muteB { "M" }, soloB { "S" };
    LevelMeterView meter;
    MeterReader reader;
    juce::Colour colour = theme::accent;
};

/** Mezclador: una tira por pista más el master. */
class MixerView : public juce::Component
{
public:
    explicit MixerView (Session&);

    void rebuild();
    void refresh();
    void releaseEdit()   { strips.clear(); master.reset(); }
    void resized() override;
    void paint (juce::Graphics& g) override   { g.fillAll (theme::background); }

private:
    Session& session;
    juce::Viewport viewport;
    juce::Component content;
    juce::OwnedArray<MixerStrip> strips;
    std::unique_ptr<MixerStrip> master;
};
} // namespace zapada
