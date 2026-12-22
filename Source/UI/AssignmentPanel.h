#pragma once

#include "Bridge/BimbierasPlugin.h"
#include "UI/LedButton.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace bimbieras {

// Per-macro assignments: 12 rows that are always visible (D2). Row k is
// pre-bound to A(k+1). A row is: point selector (A1..A60), a miniature of the
// transfer curve, and the row LED (activator). There are no "+"/"x" or "..."
// buttons and no min/max any more - the curve (including its free endpoints)
// defines the whole range (D6). Clicking the miniature opens the curve editor
// (which lives in PluginEditor so it gets the whole window).
class AssignmentPanel : public juce::Component {
public:
    explicit AssignmentPanel(BimbierasPlugin& plugin);
    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;
    void setMacro(int m);
    void refresh(const State& s);

    void setOnEditCurve(std::function<void(int)> fn) { onEditCurve_ = std::move(fn); }

private:
    void sendAssignment(int k);
    void toggleRow(int k);
    void rebuildOutItems();
    juce::Rectangle<int> sparkRect(int k) const;
    int rowPitch() const;

    BimbierasPlugin& plugin_;
    int macro_ = 0;
    State cached_;
    uint64_t lastOutMask_ = 0;
    std::function<void(int)> onEditCurve_;

    struct Row {
        juce::ComboBox out;
        LedButton led;
    };
    Row rows_[kMaxAssignments];
    juce::Label title_;
};

} // namespace bimbieras
