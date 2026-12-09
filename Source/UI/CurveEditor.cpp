#include "CurveEditor.h"

#include <cmath>

namespace bimbieras {

CurveEditor::CurveEditor(BimbierasPlugin& plugin, std::function<void()> onClose)
    : plugin_(plugin), onClose_(std::move(onClose))
{
    title_.setFont(juce::Font(13.0f, juce::Font::bold));
    title_.setColour(juce::Label::textColourId, juce::Colours::lightgrey);
    addAndMakeVisible(title_);

    back_.setButtonText("< Back");
    back_.onClick = [this] { if (onClose_) onClose_(); };
    addAndMakeVisible(back_);

    gridToggle_.setButtonText("Grid: ON");
    gridToggle_.setTooltip("Snap points to the grid on both axes");
    gridToggle_.onClick = [this] {
        settings_.gridSnap = !settings_.gridSnap;
        gridToggle_.setButtonText(settings_.gridSnap ? "Grid: ON" : "Grid: OFF");
        sendGridSettings();
        repaint();
    };
    addAndMakeVisible(gridToggle_);

    divisions_.setSliderStyle(juce::Slider::LinearHorizontal);
    divisions_.setTextBoxStyle(juce::Slider::TextBoxRight, false, 30, 18);
    divisions_.setRange(2.0, 32.0, 1.0);
    divisions_.setTooltip("Grid divisions per axis");
    divisions_.onValueChange = [this] {
        settings_.gridDivisions = static_cast<int>(divisions_.getValue());
        sendGridSettings();
        repaint();
    };
    addAndMakeVisible(divisions_);

    setOpaque(true);
}

void CurveEditor::open(int macro, int assign, const Assignment& a, const Settings& st)
{
    macro_ = macro;
    assign_ = assign;
    settings_ = st;
    dragIndex_ = -1;
    if (a.pointCount >= 2) {
        count_ = a.pointCount;
        for (int i = 0; i < count_; ++i)
            pts_[i] = a.points[i];
    } else {
        // Materialize the stored shape (linear for new assignments; legacy
        // presets keep their sound) as freely editable breakpoints.
        count_ = generatePresetPoints(a.curve, pts_, kMaxCurvePoints);
        sendPoints();
    }
    title_.setText("Curve - Macro " + juce::String(macro + 1)
                   + " / Assign " + juce::String(assign + 1), juce::dontSendNotification);
    gridToggle_.setButtonText(settings_.gridSnap ? "Grid: ON" : "Grid: OFF");
    divisions_.setValue(settings_.gridDivisions, juce::dontSendNotification);
    repaint();
}

void CurveEditor::resized()
{
    title_.setBounds(8, 4, 250, 20);
    back_.setBounds(getWidth() - 70, 4, 62, 20);
    gridToggle_.setBounds(8, getHeight() - 26, 76, 20);
    divisions_.setBounds(92, getHeight() - 26, getWidth() - 102, 20);
    plot_ = juce::Rectangle<int>(10, 30, getWidth() - 20, getHeight() - 62);
}

void CurveEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff3a3a3e));
    g.setColour(juce::Colour(0xff26262a));
    g.fillRect(plot_);

    const int div = settings_.gridDivisions;
    g.setColour(juce::Colour(0xff3a3a40));
    for (int i = 1; i < div; ++i) {
        const float fx = static_cast<float>(i) / static_cast<float>(div);
        const int x = plot_.getX() + static_cast<int>(fx * plot_.getWidth());
        const int y = plot_.getBottom() - static_cast<int>(fx * plot_.getHeight());
        g.drawVerticalLine(x, static_cast<float>(plot_.getY()), static_cast<float>(plot_.getBottom()));
        g.drawHorizontalLine(y, static_cast<float>(plot_.getX()), static_cast<float>(plot_.getRight()));
    }
    g.setColour(juce::Colour(0xff55555a));
    g.drawRect(plot_);

    if (count_ >= 2) {
        juce::Path path;
        path.startNewSubPath(toScreen(pts_[0]));
        for (int i = 1; i < count_; ++i)
            path.lineTo(toScreen(pts_[i]));
        g.setColour(juce::Colour(0xff9fd66b));
        g.strokePath(path, juce::PathStrokeType(2.0f));
    }

    for (int i = 0; i < count_; ++i) {
        const auto p = toScreen(pts_[i]);
        const bool endpoint = (i == 0 || i == count_ - 1);
        g.setColour(i == dragIndex_ ? juce::Colours::white : juce::Colour(0xffd0d0d0));
        if (endpoint)
            g.fillRect(p.x - 3.f, p.y - 3.f, 6.f, 6.f);   // fixed endpoints
        else
            g.fillEllipse(p.x - 4.f, p.y - 4.f, 8.f, 8.f);
    }

    g.setColour(juce::Colours::grey);
    g.setFont(juce::Font(10.0f));
    g.drawText("click: add point   drag: move   double-click: delete",
               plot_.getX(), plot_.getBottom() + 2, plot_.getWidth(), 14, juce::Justification::left);
}

juce::Point<float> CurveEditor::toScreen(const CurvePoint& p) const
{
    return { static_cast<float>(plot_.getX()) + p.x * static_cast<float>(plot_.getWidth()),
             static_cast<float>(plot_.getBottom()) - p.y * static_cast<float>(plot_.getHeight()) };
}

CurvePoint CurveEditor::fromScreen(juce::Point<float> p) const
{
    CurvePoint out;
    out.x = (p.x - static_cast<float>(plot_.getX())) / static_cast<float>(plot_.getWidth());
    out.y = (static_cast<float>(plot_.getBottom()) - p.y) / static_cast<float>(plot_.getHeight());
    out.x = clamp01(out.x);
    out.y = clamp01(out.y);
    return out;
}

int CurveEditor::hitPoint(juce::Point<float> p) const
{
    for (int i = 0; i < count_; ++i) {
        const auto s = toScreen(pts_[i]);
        if (s.getDistanceFrom(p) <= 8.f)
            return i;
    }
    return -1;
}

void CurveEditor::applyGrid(CurvePoint& p) const
{
    if (!settings_.gridSnap)
        return;
    const float d = static_cast<float>(settings_.gridDivisions);
    p.x = std::round(p.x * d) / d;
    p.y = std::round(p.y * d) / d;
}

void CurveEditor::mouseDown(const juce::MouseEvent& e)
{
    if (!plot_.contains(e.getPosition()))
        return;
    const auto p = e.position.toFloat();
    const int idx = hitPoint(p);
    if (idx > 0 && idx < count_ - 1) {
        dragIndex_ = idx;
    } else if (idx < 0 && count_ < kMaxCurvePoints) {
        CurvePoint np = fromScreen(p);
        applyGrid(np);
        if (np.x <= 0.f || np.x >= 1.f)
            return;
        int at = 1;
        while (at < count_ - 1 && pts_[at].x < np.x)
            ++at;
        for (int i = count_; i > at; --i)
            pts_[i] = pts_[i - 1];
        pts_[at] = np;
        ++count_;
        dragIndex_ = at;
        sendPoints();
    }
    repaint();
}

void CurveEditor::mouseDrag(const juce::MouseEvent& e)
{
    if (dragIndex_ <= 0 || dragIndex_ >= count_ - 1)
        return;
    CurvePoint p = fromScreen(e.position.toFloat());
    applyGrid(p);
    const float lo = pts_[dragIndex_ - 1].x + 0.001f;
    const float hi = pts_[dragIndex_ + 1].x - 0.001f;
    p.x = p.x < lo ? lo : (p.x > hi ? hi : p.x);
    pts_[dragIndex_] = p;
    sendPoints();
    repaint();
}

void CurveEditor::mouseUp(const juce::MouseEvent&)
{
    dragIndex_ = -1;
    repaint();
}

void CurveEditor::mouseDoubleClick(const juce::MouseEvent& e)
{
    const int idx = hitPoint(e.position.toFloat());
    if (idx > 0 && idx < count_ - 1) {
        for (int i = idx; i < count_ - 1; ++i)
            pts_[i] = pts_[i + 1];
        --count_;
        dragIndex_ = -1;
        sendPoints();
        repaint();
    }
}

void CurveEditor::sendPoints()
{
    Command c;
    c.type = CmdType::SetCurvePoints;
    c.a = macro_;
    c.b = assign_;
    c.ptCount = count_;
    for (int i = 0; i < count_; ++i)
        c.pts[i] = pts_[i];
    plugin_.uiCommand(c);
}

void CurveEditor::sendGridSettings()
{
    plugin_.uiSetSettings(settings_);
}

} // namespace bimbieras
