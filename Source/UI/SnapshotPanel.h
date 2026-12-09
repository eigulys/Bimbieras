#pragma once

#include "Bridge/BimbierasPlugin.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace bimbieras {

// Snapshots / morph surface. Two interchangeable views of the SAME X/Y morph:
//   Free   - draggable nodes on a 2D field (stored x/y).
//   Matrix - fixed 5x5 grid, S1 top-left .. S25 bottom-right, in slot order.
// Switching views keeps automation/assignments; macros re-evaluate at the
// current cursor for the new layout. Clicking a snapshot selects it and morphs
// the macros into it (or loads it into an armed A/B scene). "+" creates from
// current macros, "Save to..." captures into a chosen snapshot, "Update"
// overwrites the selected one.
class SnapshotPanel : public juce::Component {
public:
    explicit SnapshotPanel(BimbierasPlugin& plugin);
    void paint(juce::Graphics& g) override;
    void resized() override;
    void refresh(const State& s);
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;

private:
    void confirmRemove();
    void saveToMenu();
    void clickSlot(int slot);
    void setView(int view);
    juce::Rectangle<float> surfaceBounds() const;
    juce::Point<float> toScreen(float x, float y) const;
    void fromScreen(juce::Point<float> p, float& x, float& y) const;
    juce::Rectangle<float> cellRect(int slot) const;
    int nodeAt(juce::Point<float> p) const;
    int cellAt(juce::Point<float> p) const;

    BimbierasPlugin& plugin_;
    State cached_;
    uint32_t lastMask_ = 0;
    int selected_ = 0;
    int dragNode_ = -1;
    bool dragCursor_ = false;
    bool moved_ = false;
    int pressSlot_ = -1;

    juce::Label title_;
    juce::TextButton freeView_;
    juce::TextButton matrixView_;
    juce::TextButton add_;
    juce::TextButton saveTo_;
    juce::TextButton update_;
    juce::TextButton remove_;
};

} // namespace bimbieras