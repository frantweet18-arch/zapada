#pragma once

#include "Widgets.h"
#include "engine/Text.h"
#include "engine/LoopController.h"

namespace zapada
{
/** Secuenciador de pasos para un ritmo: 8 sonidos de batería por 16 pasos por compás. */
class StepSequencer : public juce::Component,
                      private juce::Timer
{
public:
    StepSequencer (Session&, LoopController&, te::EditItemID trackId, int scene);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

    static void show (Session&, LoopController&, te::AudioTrack&, int scene);

private:
    juce::Rectangle<int> gridArea() const;
    int stepsTotal() const;
    te::MidiClip* clip() const;
    bool hasNote (te::MidiClip&, int pitch, int step) const;
    void toggle (int row, int step);
    void timerCallback() override   { repaint(); }

    Session& session;
    LoopController& loop;
    te::EditItemID trackId;
    int scene;
    int bars = 1;
    juce::TextButton barsB { u8"1 compás"_s }, clearB { "Vaciar" };
    juce::Label title;
};

/** Modo Loop: pistas en filas, escenas en columnas. Cada celda es un clip en bucle. */
class LoopView : public juce::Component,
                 private juce::Timer,
                 private juce::ScrollBar::Listener
{
public:
    LoopView (Session&, LoopController&);
    ~LoopView() override;

    /** Se creó la canción en la línea de tiempo: la ventana pasa al modo Pro. */
    std::function<void()> onSongCreated;

    void rebuild()       { updateScroll(); repaint(); }
    void refresh()       { updateScroll(); repaint(); }
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override   { hoverRow = hoverCol = -2; repaint(); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    static constexpr int headerWidth = 210;
    static constexpr int sceneBarHeight = 44;
    static constexpr int rowHeight = 74;

private:
    void timerCallback() override   { repaint(); }
    juce::Rectangle<int> cellRect (int row, int col) const;
    int rowsTop() const;
    int rowY (int row) const;
    void updateScroll();
    void scrollBarMoved (juce::ScrollBar*, double newRangeStart) override;
    juce::Rectangle<int> sceneRect (int col) const;
    int colWidth() const;
    void paintCell (juce::Graphics&, te::AudioTrack&, int row, int col);
    void cellMenu (te::AudioTrack&, int scene);
    void songMenu();

    Session& session;
    LoopController& loop;
    juce::TextButton bars1 { "1" }, bars2 { "2" }, bars4 { "4" }, bars8 { "8" };
    juce::TextButton stopAll { "Parar todo" }, toSong { u8"Pasar a canción"_s };
    juce::TextButton addInstrument { "+ Instrumento" }, addDrums { u8"+ Batería"_s };
    juce::Label barsLabel { {}, "Largo de cada loop (compases):" };
    int hoverRow = -2, hoverCol = -2;
    int scrollY = 0;
    juce::ScrollBar vbar { true };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LoopView)
};
} // namespace zapada
