#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace bimbieras {

// Compact numeric field (round 9, E4): replaces the old sliders where a value
// is set by feel rather than by dragging a long track. Drag up to increase,
// down to decrease (Shift = fine, x0.1). Double-click opens an inline editor
// (Enter or focus-loss commits, Esc cancels). Disabled boxes dim. Used for
// Time/Min/Max (NotesPanel) and Speed/Inertia/Spin (MorphPanel auto strip).
class ValueBox : public juce::Component, public juce::SettableTooltipClient,
                 private juce::TextEditor::Listener {
public:
    ValueBox();

    void setRange(double lo, double hi, double step);
    void setSensitivity(double unitsPerPixel);
    void setPrecision(int decimals);
    void setTextSuffix(const juce::String& suffix);

    void setValue(double v, bool notify = false);
    double getValue() const { return value_; }
    // True while the user is dragging or typing - the panel must not overwrite
    // the value from the engine mirror mid-gesture.
    bool isBusy() const { return editing_ || dragging_; }

    std::function<void()> onValueChange;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;
    void enablementChanged() override;

private:
    void textEditorReturnKeyPressed(juce::TextEditor&) override;
    void textEditorEscapeKeyPressed(juce::TextEditor&) override;
    void textEditorFocusLost(juce::TextEditor&) override;

    void commitText();
    void hideEditor();
    double clampValue(double v) const;
    juce::String displayText() const;

    double lo_ = 0.0, hi_ = 1.0, step_ = 1.0, value_ = 0.0, sensitivity_ = 1.0;
    int decimals_ = 0;
    juce::String suffix_;
    int lastDragY_ = 0;
    bool dragging_ = false;
    bool editing_ = false;
    juce::TextEditor editor_;
};

} // namespace bimbieras
