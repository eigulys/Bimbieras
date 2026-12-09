#pragma once

#include "Bridge/BimbierasPlugin.h"
#include "Engine/Curve.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace bimbieras {

// Breakpoint curve editor (2d, R2-Q3/R2-Q4): <= 16 points, fixed endpoints
// (0,0)/(1,1), linear segments, optional snap-to-grid on both axes (default 12
// divisions). A single freely editable curve — no preset dropdown.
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

private:
    void sendPoints();
    void sendGridSettings();
    void applyGrid(CurvePoint& p) const;
    juce::Point<float> toScreen(const CurvePoint& p) const;
    CurvePoint fromScreen(juce::Point<float> p) const;
    int hitPoint(juce::Point<float> p) const;

    BimbierasPlugin& plugin_;
    std::function<void()> onClose_;
    int macro_ = 0, assign_ = 0;
    CurvePoint pts_[kMaxCurvePoints] = {};
    int count_ = 0;
    int dragIndex_ = -1;
    Settings settings_;

    juce::Label title_;
    juce::TextButton back_;
    juce::TextButton gridToggle_;
    juce::Slider divisions_;
    juce::Rectangle<int> plot_;
};

} // namespace bimbieras
