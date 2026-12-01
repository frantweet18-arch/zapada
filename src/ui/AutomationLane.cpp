#include "ArrangeView.h"
#include <cmath>

namespace zapada
{
namespace
{
constexpr int laneMargin = 14;
}

//==============================================================================
AutomationHeader::AutomationHeader (Session& s, te::EditItemID id, ArrangeView& a,
                                    const juce::StringArray& labels, int selected)
    : session (s), trackId (id), arrange (a)
{
    juce::ignoreUnused (session);

    title.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, theme::dim);
    addAndMakeVisible (title);

    int i = 1;

    for (auto& l : labels)
        target.addItem (l, i++);

    target.setSelectedId (selected + 1, juce::dontSendNotification);
    target.onChange = [this] { arrange.setAutomationTarget (trackId, target.getSelectedId() - 1); };
    addAndMakeVisible (target);

    clearB.onClick = [this] { arrange.clearAutomationCurve (trackId); };
    closeB.onClick = [this] { arrange.hideAutomation (trackId); };
    clearB.setTooltip ("Quita todos los puntos de esta curva");
    addAndMakeVisible (clearB);
    addAndMakeVisible (closeB);
}

void AutomationHeader::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f, 2.0f);
    g.setColour (theme::panel.darker (0.2f));
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (theme::accent);
    g.fillRoundedRectangle (r.withWidth (4.0f), 2.0f);
}

void AutomationHeader::resized()
{
    auto r = getLocalBounds().reduced (14, 8);
    title.setBounds (r.removeFromTop (20));
    r.removeFromTop (4);
    target.setBounds (r.removeFromTop (28));
    r.removeFromTop (8);
    auto row = r.removeFromTop (26);
    clearB.setBounds (row.removeFromLeft (108));
    row.removeFromLeft (6);
    closeB.setBounds (row.removeFromLeft (70));
}

//==============================================================================
AutomationLane::AutomationLane (Session& s, te::EditItemID id, ArrangeView& a, te::AutomatableParameter::Ptr p, juce::Colour c)
    : session (s), trackId (id), arrange (a), param (std::move (p)), colour (c)
{
}

float AutomationLane::yToValue (double y) const
{
    const double n = juce::jlimit (0.0, 1.0, 1.0 - (y - laneMargin) / (double) std::max (1, getHeight() - 2 * laneMargin));
    return param->valueRange.convertFrom0to1 ((float) n);
}

double AutomationLane::valueToY (float value) const
{
    const double n = juce::jlimit (0.0, 1.0, (double) param->valueRange.convertTo0to1 (value));
    return laneMargin + (1.0 - n) * (double) (getHeight() - 2 * laneMargin);
}

int AutomationLane::pointAt (juce::Point<int> p) const
{
    if (param == nullptr)
        return -1;

    auto& curve = param->getCurve();

    for (int i = 0; i < curve.getNumPoints(); ++i)
    {
        const double x = arrange.timeToX (curve.getPointTime (i).inSeconds());
        const double y = valueToY (curve.getPointValue (i));

        if (std::hypot (x - p.x, y - p.y) < 10.0)
            return i;
    }

    return -1;
}

void AutomationLane::clearCurve()
{
    if (param != nullptr)
    {
        param->getCurve().clear (&session.getEdit().getUndoManager());
        session.markDirty();
        repaint();
    }
}

void AutomationLane::paint (juce::Graphics& g)
{
    g.setColour (theme::background.darker (0.15f));
    g.fillRect (getLocalBounds());

    if (param == nullptr)
        return;

    // grilla de compases
    const double bar = session.getBarSeconds();
    const double t0 = arrange.xToTime (0.0), t1 = arrange.xToTime ((double) getWidth());

    for (double b = std::floor (t0 / bar) * bar; b < t1; b += bar)
    {
        g.setColour (theme::line.withAlpha (0.6f));
        g.fillRect ((float) arrange.timeToX (b), 0.0f, 1.0f, (float) getHeight());
    }

    // guías horizontales (0, 25, 50, 75 y 100 %)
    for (int i = 0; i <= 4; ++i)
    {
        const float y = (float) laneMargin + (float) i * (float) (getHeight() - 2 * laneMargin) / 4.0f;
        g.setColour (theme::line.withAlpha (i == 2 ? 0.7f : 0.35f));
        g.fillRect (0.0f, y, (float) getWidth(), 1.0f);
    }

    auto& curve = param->getCurve();
    const int n = curve.getNumPoints();
    const float base = param->getCurrentBaseValue();

    g.setColour (theme::dim);
    g.setFont (juce::FontOptions (12.5f));
    g.drawText (param->getParameterName(), 8, 2, getWidth() - 16, 14, juce::Justification::centredLeft);

    if (n == 0)
    {
        const float y = (float) valueToY (base);
        g.setColour (colour.withAlpha (0.55f));

        for (float x = 0.0f; x < (float) getWidth(); x += 12.0f)
            g.fillRect (x, y - 1.0f, 6.0f, 2.0f);

        g.setColour (theme::dim);
        g.setFont (juce::FontOptions (13.0f));
        g.drawText (u8"Clic para agregar un punto · clic derecho en un punto para curvarlo"_s, getLocalBounds().reduced (10, 0),
                    juce::Justification::centred);
        return;
    }

    juce::Path line;
    bool first = true;

    for (int x = 0; x <= getWidth(); x += 2)
    {
        const float v = curve.getValueAt (session.toTime (std::max (0.0, arrange.xToTime ((double) x))), base);
        const float y = (float) valueToY (v);

        if (first)
        {
            line.startNewSubPath ((float) x, y);
            first = false;
        }
        else
        {
            line.lineTo ((float) x, y);
        }
    }

    juce::Path fill (line);
    fill.lineTo ((float) getWidth(), (float) getHeight());
    fill.lineTo (0.0f, (float) getHeight());
    fill.closeSubPath();
    g.setColour (colour.withAlpha (0.14f));
    g.fillPath (fill);
    g.setColour (colour);
    g.strokePath (line, juce::PathStrokeType (2.2f));

    for (int i = 0; i < n; ++i)
    {
        const float x = (float) arrange.timeToX (curve.getPointTime (i).inSeconds());
        const float y = (float) valueToY (curve.getPointValue (i));
        g.setColour (i == dragging ? juce::Colours::white : colour.brighter (0.4f));
        g.fillEllipse (x - 5.5f, y - 5.5f, 11.0f, 11.0f);
        g.setColour (theme::background);
        g.drawEllipse (x - 5.5f, y - 5.5f, 11.0f, 11.0f, 1.5f);
    }

    // posición actual del cursor
    const float px = (float) arrange.timeToX (session.getPositionSeconds());
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.fillRect (px, 0.0f, 1.0f, (float) getHeight());
}

void AutomationLane::mouseDown (const juce::MouseEvent& e)
{
    if (param == nullptr)
        return;

    auto& curve = param->getCurve();
    auto* um = &session.getEdit().getUndoManager();
    const int idx = pointAt (e.getPosition());

    if (e.mods.isPopupMenu())
    {
        if (idx >= 0)
        {
            pointMenu (idx);
        }
        else
        {
            juce::PopupMenu m;
            m.addItem (1, "Borrar toda la curva");
            m.showMenuAsync ({}, [this] (int r) { if (r == 1) clearCurve(); });
        }

        return;
    }

    if (idx >= 0)
    {
        dragging = idx;
    }
    else
    {
        const double grid = session.getBarSeconds() / 16.0;
        const double t = std::max (0.0, std::round (arrange.xToTime ((double) e.x) / grid) * grid);
        dragging = curve.addPoint (session.toTime (t), yToValue (e.y), 0.0f, um);
        session.markDirty();
    }

    repaint();
}

void AutomationLane::mouseDrag (const juce::MouseEvent& e)
{
    if (param == nullptr || dragging < 0)
        return;

    const double grid = session.getBarSeconds() / 16.0;
    const double t = std::max (0.0, std::round (arrange.xToTime ((double) e.x) / grid) * grid);
    dragging = param->getCurve().movePoint (*param, dragging, session.toTime (t), yToValue (e.y), false,
                                            &session.getEdit().getUndoManager());
    session.markDirty();
    repaint();
}

void AutomationLane::mouseUp (const juce::MouseEvent&)
{
    dragging = -1;
    repaint();
}

void AutomationLane::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (param == nullptr)
        return;

    const int idx = pointAt (e.getPosition());

    if (idx >= 0)
    {
        param->getCurve().removePoint (idx, &session.getEdit().getUndoManager());
        dragging = -1;
        session.markDirty();
        repaint();
    }
}

void AutomationLane::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (e.mods.isCommandDown() || e.mods.isCtrlDown())
        arrange.zoomAt ((double) e.x, std::pow (1.25, (double) w.deltaY * 3.0));
    else if (e.mods.isShiftDown() || std::abs (w.deltaX) > std::abs (w.deltaY))
        arrange.scrollBy (-(double) (std::abs (w.deltaX) > 0 ? w.deltaX : w.deltaY) * 220.0 / arrange.getPixelsPerSecond());
    else
        Component::mouseWheelMove (e, w);
}

void AutomationLane::pointMenu (int index)
{
    juce::PopupMenu m;
    m.addItem (1, "Borrar el punto");
    m.addSeparator();
    m.addSectionHeader (u8"Forma del tramo hasta el próximo punto"_s);
    m.addItem (2, "Recto");
    m.addItem (3, u8"Curva suave (arranca lento)"_s);
    m.addItem (4, u8"Curva suave (arranca rápido)"_s);

    te::AutomatableParameter::Ptr p = param;
    Session* sp = &session;
    ArrangeView* av = &arrange;

    m.showMenuAsync ({}, [p, sp, av, index] (int r)
    {
        if (p == nullptr || index >= p->getCurve().getNumPoints())
            return;

        auto* um = &sp->getEdit().getUndoManager();

        if (r == 1)       p->getCurve().removePoint (index, um);
        else if (r == 2)  p->getCurve().setCurveValue (index, 0.0f, um);
        else if (r == 3)  p->getCurve().setCurveValue (index, 0.6f, um);
        else if (r == 4)  p->getCurve().setCurveValue (index, -0.6f, um);

        sp->markDirty();
        av->repaintLanes();
    });
}
} // namespace zapada
