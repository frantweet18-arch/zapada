#pragma once

#include "MixerView.h"

namespace zapada
{
/** Cadena de efectos de una pista (o del master): los efectos que quieras, en el orden que quieras. */
class EffectsView : public juce::Component
{
public:
    explicit EffectsView (Session&);
    ~EffectsView() override;

    /** Pide abrir la curva de automatización de un parámetro de un efecto (parámetro n del efecto). */
    std::function<void (te::AudioTrack&, te::Plugin&, int paramIndex)> onAutomate;

    void rebuild();
    void refresh();
    void releaseEdit();
    void resized() override;
    void paint (juce::Graphics& g) override   { g.fillAll (theme::background); }

    /** Elige qué cadena se ve: una pista (por id) o el master (id inválido). */
    void select (te::EditItemID trackOrInvalid);

private:
    class TargetList;
    class ChainPanel;
    class FxBox;

    juce::String signature() const;
    void changed();

    Session& session;
    te::EditItemID selected;      // inválido = master
    std::unique_ptr<TargetList> targets;
    juce::Viewport viewport;
    std::unique_ptr<ChainPanel> chain;
    juce::Label hint;
    juce::String lastSignature;
};
} // namespace zapada
