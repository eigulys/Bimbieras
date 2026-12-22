#include "AssignmentPanel.h"
#include "Engine/Curve.h"

namespace bimbieras {

AssignmentPanel::AssignmentPanel(BimbierasPlugin& plugin)
    : plugin_(plugin)
{
    cached_ = makeDefaultState();

    title_.setText("Assignments", juce::dontSendNotification);
    title_.setFont(juce::Font(13.0f, juce::Font::bold));
    title_.setColour(juce::Label::textColourId, juce::Colours::lightgrey);
    addAndMakeVisible(title_);

    for (int k = 0; k < kMaxAssignments; ++k) {
        Row& r = rows_[k];
        r.out.onChange = [this, k] { sendAssignment(k); };
        r.out.setTooltip("Assignment point (internal controller) this macro drives");
        addAndMakeVisible(r.out);

        // LED = row activator (D2/D3): off freezes the point, nothing is sent.
        // The curve shape is clicked directly to open the editor (no "..." button).
        r.led.setTooltip("Activate / deactivate this assignment (curve and point are kept)");
        r.led.onClick = [this, k] { toggleRow(k); };
        addAndMakeVisible(r.led);
    }
}

int AssignmentPanel::rowPitch() const
{
    return (getHeight() - 28 - 4) / kMaxAssignments;
}

juce::Rectangle<int> AssignmentPanel::sparkRect(int k) const
{
    const int pitch = rowPitch();
    // Fills the space between the point selector and the row LED.
    return { 56, 28 + k * pitch + (pitch - 16) / 2, getWidth() - 56 - 30, 16 };
}

void AssignmentPanel::paint(juce::Graphics& g)
{
    g.setColour(juce::Colour(0xff3a3a3e));
    g.fillRoundedRectangle(getLocalBounds().toFloat(), 6.0f);

    for (int k = 0; k < kMaxAssignments; ++k) {
        const auto r = sparkRect(k).toFloat();
        g.setColour(juce::Colour(0xff26262a));
        g.fillRect(r);
        g.setColour(juce::Colour(0xff4a4a50));
        g.drawRect(r);

        // Transfer shape = the curve itself (no min/max any more, D6).
        const Assignment& a = cached_.assigns[macro_][k];
        juce::Path p;
        const int steps = 24;
        for (int i = 0; i <= steps; ++i) {
            const float x = static_cast<float>(i) / static_cast<float>(steps);
            const float y = a.pointCount >= 2
                ? applyCurvePoints(a.points, a.pointCount, x)
                : applyCurve(a.curve, x);
            const float px = r.getX() + x * r.getWidth();
            const float py = r.getBottom() - clamp01(y) * r.getHeight();
            if (i == 0)
                p.startNewSubPath(px, py);
            else
                p.lineTo(px, py);
        }
        g.setColour(a.active ? juce::Colour(0xff9fd66b) : juce::Colour(0xff55555a));
        g.strokePath(p, juce::PathStrokeType(1.5f));
    }
}

void AssignmentPanel::resized()
{
    title_.setBounds(8, 4, getWidth() - 16, 20);
    const int pitch = rowPitch();
    for (int k = 0; k < kMaxAssignments; ++k) {
        Row& r = rows_[k];
        const int y = 28 + k * pitch + (pitch - 20) / 2;
        r.out.setBounds(8, y, 44, 20);
        r.led.setBounds(getWidth() - 22, y + 1, 18, 18);
    }
}

void AssignmentPanel::mouseDown(const juce::MouseEvent& e)
{
    // Clicking a curve miniature opens the curve editor for that row (D/Next 3).
    if (e.mods.isPopupMenu() || !onEditCurve_)
        return;
    for (int k = 0; k < kMaxAssignments; ++k)
        if (sparkRect(k).contains(e.position.toInt())) {
            onEditCurve_(k);
            return;
        }
}

void AssignmentPanel::setMacro(int m)
{
    macro_ = m;
    title_.setText("Assignments - Macro " + juce::String(m + 1), juce::dontSendNotification);
    repaint();
}

void AssignmentPanel::rebuildOutItems()
{
    for (int k = 0; k < kMaxAssignments; ++k) {
        auto& combo = rows_[k].out;
        const int prev = combo.getSelectedId();
        combo.clear(juce::dontSendNotification);
        for (int i = 0; i < kMaxOuts; ++i)
            if (cached_.outActive & (1ull << i))
                combo.addItem("A" + juce::String(outNumber(i)), i + 1);
        combo.setSelectedId(prev, juce::dontSendNotification);
    }
}

void AssignmentPanel::sendAssignment(int k)
{
    const Row& r = rows_[k];
    if (r.out.getSelectedId() <= 0)
        return;
    Command c;
    c.type = CmdType::SetAssignment;
    c.a = macro_;
    c.b = k;
    c.out = r.out.getSelectedId() - 1;
    c.curve = cached_.assigns[macro_][k].curve;
    plugin_.uiCommand(c);
}

void AssignmentPanel::toggleRow(int k)
{
    const bool nowOn = !cached_.assigns[macro_][k].active;
    Command c;
    c.type = CmdType::SetAssignActive;
    c.a = macro_;
    c.b = k;
    c.x = nowOn ? 1.f : 0.f;
    plugin_.uiCommand(c);
}

void AssignmentPanel::refresh(const State& s)
{
    cached_ = s;
    if (s.outActive != lastOutMask_) {
        lastOutMask_ = s.outActive;
        rebuildOutItems();
    }
    for (int k = 0; k < kMaxAssignments; ++k) {
        const Assignment& a = s.assigns[macro_][k];
        Row& r = rows_[k];
        if (r.out.getSelectedId() != a.out + 1)
            r.out.setSelectedId(a.out + 1, juce::dontSendNotification);
        r.led.setOn(a.active);
        r.out.setAlpha(a.active ? 1.0f : 0.6f);
    }
    repaint();
}

} // namespace bimbieras
