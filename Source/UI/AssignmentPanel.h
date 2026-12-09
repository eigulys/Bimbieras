#pragma once

#include "Bridge/BimbierasPlugin.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace bimbieras {

// Per-macro assignment list: point selector (A1..A60), a miniature of the
// effective transfer curve, "..." curve editor and "x". Min/Max sliders are
// gone — the transfer curve covers range shaping; stored min/max of legacy
// projects still apply and are drawn into the miniature. The curve editor
// itself lives in PluginEditor so it gets the whole window.
class AssignmentPanel : public juce::Component {
public:
    explicit AssignmentPanel(BimbierasPlugin& plugin);
    void paint(juce::Graphics& g) override;
    void resized() override;
    void setMacro(int m);
    void refresh(const State& s);

    void setOnEditCurve(std::function<void(int)> fn) { onEditCurve_ = std::move(fn); }

private:
    void sendAssignment(int k);
    void rebuildOutItems();
    void updateRows();
    juce::Rectangle<int> sparkRect(int k) const;

    BimbierasPlugin& plugin_;
    int macro_ = 0;
    State cached_;
    uint64_t lastOutMask_ = 0;
    int lastCount_ = -1;
    std::function<void(int)> onEditCurve_;

    struct Row {
        juce::ComboBox out;
        juce::TextButton edit;
        juce::TextButton remove;
    };
    Row rows_[kMaxAssignments];
    juce::Label title_;
    juce::TextButton add_;
};

} // namespace bimbieras
