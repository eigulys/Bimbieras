#pragma once

#include "Bridge/BimbierasPlugin.h"
#include "Engine/Curve.h"
#include "UI/CurvePresets.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace bimbieras {

// Breakpoint curve editor (2d, R2-Q3/R2-Q4): <= 16 points, linear segments,
// optional snap-to-grid on both axes (default 12 divisions). Endpoints keep a
// pinned X (0 and 1) but their Y is freely draggable, which is how a range gets
// inverted (D7) - the miniature in AssignmentPanel draws the same points.
// Endpoint X is welded after every snap (#5), and interior breakpoints stay
// kCurveBoundaryGap away from the boundary, so no point can look like an
// endpoint while keeping a residual gap that jumps the output at the range end.
// That strip is not dead space: a click inside it grabs the nearest endpoint
// (R13) - the wall itself is the range/inversion handle.
// Below the grid row sits the global preset bank (D8): pick, save, apply, delete.
class CurveEditor : public juce::Component {
public:
    CurveEditor(BimbierasPlugin& plugin, std::function<void()> onClose);
    void open(int macro, int assign, const Assignment& a, const Settings& st);
    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;

    // Dev-only: lets BimbierasPreview render the inline preset-name row (R10-Q3).
    void showPresetSaveRow() { enterSaveMode(); }

private:
    void sendPoints();
    void sendGridSettings();
    void applyGrid(CurvePoint& p) const;
    juce::Point<float> toScreen(const CurvePoint& p) const;
    CurvePoint fromScreen(juce::Point<float> p) const;
    int hitPoint(juce::Point<float> p, bool endpointPriority = true) const;
    bool isEndpoint(int idx) const { return idx == 0 || idx == count_ - 1; }
    int gridRowY() const;
    int presetRowY() const;

    void refreshPresetList();
    juce::String suggestedPresetName() const;
    void enterSaveMode();
    void exitSaveMode();
    void commitSave();
    void applySelectedPreset();
    void deleteSelectedPreset();

    BimbierasPlugin& plugin_;
    std::function<void()> onClose_;
    int macro_ = 0, assign_ = 0;
    int presetHint_ = CurveCustom;   // stored shape when opened, for the suggested name
    CurvePoint pts_[kMaxCurvePoints] = {};
    int count_ = 0;
    int dragIndex_ = -1;
    Settings settings_;
    CurvePresets presets_;
    bool saveMode_ = false;

    juce::Label title_;
    juce::TextButton back_;
    juce::TextButton gridToggle_;
    juce::Slider divisions_;
    juce::ComboBox presetCombo_;
    juce::TextButton presetSave_;
    juce::TextButton presetApply_;
    juce::TextButton presetDelete_;
    juce::TextEditor presetName_;
    juce::TextButton presetOk_;
    juce::TextButton presetCancel_;
    juce::Rectangle<int> plot_;
};

} // namespace bimbieras
