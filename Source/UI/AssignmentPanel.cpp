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

    add_.setButtonText("+");
    add_.setTooltip("Add assignment (up to 12 per macro)");
    add_.onClick = [this] {
        Command c;
        c.type = CmdType::AddAssignment;
        c.a = macro_;
        plugin_.uiCommand(c);
    };
    addAndMakeVisible(add_);

    for (int k = 0; k < kMaxAssignments; ++k) {
        Row& r = rows_[k];
        r.out.onChange = [this, k] { sendAssignment(k); };
        r.out.setTooltip("Assignment point (internal controller) this macro drives");
        addChildComponent(r.out);

        r.edit.setButtonText("...");
        r.edit.setTooltip("Edit the curve (breakpoints, grid snap)");
        r.edit.onClick = [this, k] {
            if (onEditCurve_ && k < cached_.assignCount[macro_])
                onEditCurve_(k);
        };
        addChildComponent(r.edit);

        r.remove.setButtonText("x");
        r.remove.setColour(juce::TextButton::textColourOffId, juce::Colour(0xffcc7777));
        r.remove.onClick = [this, k] {
            Command c;
            c.type = CmdType::RemoveAssignment;
            c.a = macro_;
            c.b = k;
            plugin_.uiCommand(c);
        };
        addChildComponent(r.remove);
    }
}

void AssignmentPanel::paint(juce::Graphics& g)
{
    g.setColour(juce::Colour(0xff3a3a3e));
    g.fillRoundedRectangle(getLocalBounds().toFloat(), 6.0f);

    const bool macroOn = (cached_.macroActive & (1u << macro_)) != 0;
    const int count = macroOn ? cached_.assignCount[macro_] : 0;
    for (int k = 0; k < count; ++k) {
        const auto r = sparkRect(k).toFloat();
        g.setColour(juce::Colour(0xff26262a));
        g.fillRect(r);
        g.setColour(juce::Colour(0xff4a4a50));
        g.drawRect(r);

        // Effective transfer: curve shape mapped through the stored min/max.
        const Assignment& a = cached_.assigns[macro_][k];
        juce::Path p;
        const int steps = 24;
        for (int i = 0; i <= steps; ++i) {
            const float x = static_cast<float>(i) / static_cast<float>(steps);
            const float cv = a.pointCount >= 2
                ? applyCurvePoints(a.points, a.pointCount, x)
                : applyCurve(a.curve, x);
            const float y = clamp01(a.min + cv * (a.max - a.min));
            const float px = r.getX() + x * r.getWidth();
            const float py = r.getBottom() - y * r.getHeight();
            if (i == 0)
                p.startNewSubPath(px, py);
            else
                p.lineTo(px, py);
        }
        g.setColour(juce::Colour(0xff9fd66b));
        g.strokePath(p, juce::PathStrokeType(1.5f));
    }
}

juce::Rectangle<int> AssignmentPanel::sparkRect(int k) const
{
    return { 56, 31 + k * 22, getWidth() - 112, 14 };
}

void AssignmentPanel::resized()
{
    title_.setBounds(8, 4, getWidth() - 40, 20);
    add_.setBounds(getWidth() - 30, 4, 26, 20);
    for (int k = 0; k < kMaxAssignments; ++k) {
        Row& r = rows_[k];
        const int y = 28 + k * 22;
        r.out.setBounds(8, y, 44, 20);
        r.edit.setBounds(getWidth() - 50, y, 24, 20);
        r.remove.setBounds(getWidth() - 24, y, 20, 20);
    }
}

void AssignmentPanel::setMacro(int m)
{
    macro_ = m;
    lastCount_ = -1;   // force row refresh
    title_.setText("Assignments - Macro " + juce::String(m + 1), juce::dontSendNotification);
    repaint();
}

void AssignmentPanel::updateRows()
{
    const bool macroOn = (cached_.macroActive & (1u << macro_)) != 0;
    const int count = macroOn ? cached_.assignCount[macro_] : 0;
    for (int k = 0; k < kMaxAssignments; ++k) {
        const bool on = k < count;
        rows_[k].out.setVisible(on);
        rows_[k].edit.setVisible(on);
        rows_[k].remove.setVisible(on);
    }
    add_.setVisible(macroOn && count < kMaxAssignments);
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
    if (k >= cached_.assignCount[macro_])
        return;
    const Row& r = rows_[k];
    if (r.out.getSelectedId() <= 0)
        return;
    Command c;
    c.type = CmdType::SetAssignment;
    c.a = macro_;
    c.b = k;
    c.out = r.out.getSelectedId() - 1;
    // Min/Max have no UI any more: keep whatever the state holds (legacy
    // projects) so changing the point never reshapes the range silently.
    c.x = cached_.assigns[macro_][k].min;
    c.y = cached_.assigns[macro_][k].max;
    c.curve = cached_.assigns[macro_][k].curve;
    plugin_.uiCommand(c);
}

void AssignmentPanel::refresh(const State& s)
{
    cached_ = s;
    if (s.outActive != lastOutMask_) {
        lastOutMask_ = s.outActive;
        rebuildOutItems();
    }
    const bool macroOn = (s.macroActive & (1u << macro_)) != 0;
    const int count = macroOn ? s.assignCount[macro_] : 0;
    if (count != lastCount_) {
        lastCount_ = count;
        updateRows();
    }

    for (int k = 0; k < count; ++k) {
        const Assignment& a = s.assigns[macro_][k];
        Row& r = rows_[k];
        if (r.out.getSelectedId() != a.out + 1)
            r.out.setSelectedId(a.out + 1, juce::dontSendNotification);
    }
    repaint();
}

} // namespace bimbieras
