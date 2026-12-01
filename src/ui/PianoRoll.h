#pragma once

#include "Widgets.h"

namespace zapada
{
/** Editor de notas de un clip MIDI: agregar, mover, alargar, borrar y cambiar la fuerza. */
class PianoRoll : public juce::Component,
                  private juce::Timer
{
public:
    explicit PianoRoll (Session&);
    ~PianoRoll() override;

    void setClip (te::MidiClip*);
    te::MidiClip* getClip() const noexcept      { return clip.get(); }

    std::function<void()> onClose;

    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;

    static constexpr int toolbarHeight = 36;
    static constexpr int keysWidth = 58;
    static constexpr int velocityHeight = 64;

private:
    double xToBeat (double x) const;
    double beatToX (double beat) const;
    int yToNote (double y) const;
    double noteToY (int note) const;
    double gridBeats() const;
    juce::Rectangle<int> gridArea() const;
    juce::Rectangle<int> velocityArea() const;
    te::MidiNote* noteAt (juce::Point<int>, bool& onRightEdge) const;
    void preview (int note, int velocity);
    void timerCallback() override;
    void fitToClip();

    Session& session;
    te::MidiClip::Ptr clip;
    juce::Label title;
    juce::ComboBox grid;
    juce::TextButton quantiseB { "Cuantizar" }, closeB { "Cerrar" };

    double ppb = 60.0;           // píxeles por pulso
    double rowH = 15.0;
    double scrollY = 0.0;        // en píxeles
    te::MidiNote* selected = nullptr;
    enum class Drag { none, move, resize, velocity } drag = Drag::none;
    double dragBeatOffset = 0.0;
    int lastPreviewNote = -1;
    int pendingOff = -1;
    bool needsFit = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PianoRoll)
};
} // namespace zapada
