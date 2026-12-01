#pragma once

#include "Widgets.h"

namespace zapada
{
class ArrangeView;

/** Encabezado de una pista: nombre, instrumento, armar, silenciar, solo. */
class TrackHeader : public juce::Component
{
public:
    TrackHeader (Session&, te::EditItemID trackId, ArrangeView& owner);

    te::EditItemID getTrackId() const noexcept   { return trackId; }
    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    te::AudioTrack* track() const;
    void armClicked();

    Session& session;
    te::EditItemID trackId;
    ArrangeView& arrange;
    juce::Label nameLabel;
    juce::TextButton instrumentB;
    IconButton armB { IconButton::Icon::record, theme::record };
    juce::TextButton muteB { "M" }, soloB { "S" }, monitorB { "Escuchar" }, autoB { "Auto" };
    IconButton deleteB { IconButton::Icon::cross };
    juce::String feeder;
};

/** La parte de una pista donde viven los clips. */
class ClipLane : public juce::Component
{
public:
    ClipLane (Session&, te::EditItemID trackId, ArrangeView& owner);

    te::EditItemID getTrackId() const noexcept   { return trackId; }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    te::AudioTrack* track() const;
    te::Clip* clipAt (juce::Point<int>) const;
    void showClipMenu (te::Clip&);

    Session& session;
    te::EditItemID trackId;
    ArrangeView& arrange;

    enum class Drag { none, move, resize } drag = Drag::none;
    te::Clip::Ptr dragged;
    double dragOrigStart = 0.0, dragOrigEnd = 0.0;
    te::AudioTrack* dragTrackNow = nullptr;
};

/** Encabezado de un carril de automatizacion: que parametro se dibuja. */
class AutomationHeader : public juce::Component
{
public:
    AutomationHeader (Session&, te::EditItemID trackId, ArrangeView& owner,
                      const juce::StringArray& labels, int selected);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    Session& session;
    te::EditItemID trackId;
    ArrangeView& arrange;
    juce::ComboBox target;
    juce::TextButton clearB { "Borrar curva" }, closeB { "Cerrar" };
    juce::Label title { {}, "Automatizar" };
};

/** Carril de automatizacion: una curva de puntos que mueve un parametro a lo largo de la cancion. */
class AutomationLane : public juce::Component
{
public:
    AutomationLane (Session&, te::EditItemID trackId, ArrangeView& owner, te::AutomatableParameter::Ptr, juce::Colour);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    void clearCurve();
    te::EditItemID getTrackId() const noexcept   { return trackId; }

private:
    float yToValue (double y) const;
    double valueToY (float value) const;
    int pointAt (juce::Point<int>) const;
    void pointMenu (int index);

    Session& session;
    te::EditItemID trackId;
    ArrangeView& arrange;
    te::AutomatableParameter::Ptr param;
    juce::Colour colour;
    int dragging = -1;
};

/** Regla con compases: clic = mover el cursor, arrastrar = marcar la zona de bucle. */
class TimeRuler : public juce::Component
{
public:
    explicit TimeRuler (ArrangeView& o) : arrange (o) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    ArrangeView& arrange;
    double dragStartSeconds = 0.0;
};

/** Línea de tiempo del modo Pro. */
class ArrangeView : public juce::Component,
                    public juce::FileDragAndDropTarget,
                    private juce::ScrollBar::Listener,
                    private juce::ChangeListener
{
public:
    explicit ArrangeView (Session&);
    ~ArrangeView() override;

    /** Cambió la lista de pistas o su contenido. */
    void rebuild();

    /** Abre (o cierra) el carril de automatizacion de una pista, con el parametro elegido. */
    void showAutomation (te::EditItemID track, int targetIndex);
    void hideAutomation (te::EditItemID track);
    void toggleAutomation (te::EditItemID track);
    bool isAutomationShown (te::EditItemID track) const;
    void setAutomationTarget (te::EditItemID track, int targetIndex);
    void clearAutomationState()   { autoRows.clear(); }
    /** Suelta todo lo que se tiene del proyecto (antes de cerrarlo). */
    void releaseEdit();
    void clearAutomationCurve (te::EditItemID track);

    /** Playhead, botones, etc. (30 veces por segundo). */
    void refresh();

    // zoom y desplazamiento
    double getPixelsPerSecond() const noexcept      { return pps; }
    double getViewStart() const noexcept            { return viewStart; }
    double timeToX (double seconds) const           { return (seconds - viewStart) * pps; }
    double xToTime (double x) const                 { return x / pps + viewStart; }
    double snap (double seconds) const;

    te::Clip* getSelectedClip() const               { return selected.get(); }
    void selectClip (te::Clip*);

    /** Pedimos abrir un clip MIDI en el piano roll. */
    std::function<void (te::MidiClip&)> onEditMidiClip;
    /** Un clip se seleccionó o se borró (para el piano roll). */
    std::function<void()> onSelectionChanged;

    int laneIndexAtY (int y) const;
    te::AudioTrack* trackAtScreenY (int screenY) const;

    juce::AudioThumbnail& getThumbnail (const juce::File&);
    void zoomAt (double xInLane, double factor);
    void scrollBy (double seconds);
    void repaintLanes();
    double getProjectEnd() const;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int x, int y) override;

    static constexpr int headerWidth = 244;
    static constexpr int rulerHeight = 30;
    static constexpr int rowHeight = 88;
    static constexpr int automationHeight = 118;

private:
    friend class ClipLane;
    friend class TrackHeader;
    friend class TimeRuler;

    void scrollBarMoved (juce::ScrollBar*, double newRangeStart) override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void updateScrollBar();
    void layoutRows();

    Session& session;
    double pps = 46.0;          // píxeles por segundo
    double viewStart = 0.0;     // segundos

    te::Clip::Ptr selected;

    TimeRuler ruler { *this };
    juce::Viewport viewport;
    juce::Component rows;
    juce::OwnedArray<TrackHeader> headers;
    juce::OwnedArray<ClipLane> lanes;
    juce::OwnedArray<AutomationHeader> autoHeaders;
    juce::OwnedArray<AutomationLane> autoLanes;

    struct AutoRow { te::EditItemID track; int targetIndex = 0; };
    std::vector<AutoRow> autoRows;
    struct RowPair { juce::Component* header; juce::Component* body; int height; };
    std::vector<RowPair> rowPairs;
    juce::ScrollBar hScroll { false };

    juce::AudioFormatManager formats;
    juce::AudioThumbnailCache thumbCache { 16 };
    std::map<juce::String, std::unique_ptr<juce::AudioThumbnail>> thumbs;

    class Playhead : public juce::Component
    {
    public:
        explicit Playhead (ArrangeView& a) : owner (a) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override;
    private:
        ArrangeView& owner;
    };

    Playhead playheadView { *this };
    double lastPlayheadX = -1.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ArrangeView)
};
} // namespace zapada
