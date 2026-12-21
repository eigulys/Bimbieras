#pragma once

#include "Bridge/BimbierasPlugin.h"
#include "UI/Theme.h"
#include "UI/MacroPanel.h"
#include "UI/OutPanel.h"
#include "UI/AssignmentPanel.h"
#include "UI/MorphPanel.h"
#include "UI/SnapshotPanel.h"
#include "UI/NotesPanel.h"
#include "UI/CurveEditor.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace bimbieras {

// The whole UI is laid out once at the base size (kWidth x kHeight) inside
// content_; resizing scales that component uniformly (AffineTransform), so
// panels, fonts and knobs keep their proportions instead of stretching.
// Host resizes with a different aspect ratio letterbox (centre) the content.
class PluginEditor : public juce::Component, private juce::Timer {
public:
    explicit PluginEditor(BimbierasPlugin& plugin);
    ~PluginEditor() override;

    void paint(juce::Graphics& g) override;
    void resized() override;

    // Dev-only hook for BimbierasPreview (renders the curve overlay offscreen);
    // the plugin itself reaches the editor through AssignmentPanel's "..." row.
    void showCurveEditorForPreview(int macro, int row, bool presetSaveRow = false);

    static constexpr int kWidth  = 760;
    static constexpr int kHeight = 600;
    static constexpr int kMinWidth  = 700;
    static constexpr int kMinHeight = 553;
    static constexpr int kMaxWidth  = 2000;
    static constexpr int kMaxHeight = 1579;

private:
    struct Content : juce::Component {
        std::function<void()> onResized;
        void resized() override { if (onResized) onResized(); }
    };

    void timerCallback() override;
    void selectMacro(int m);
    void layoutBase();
    void openCurve(int k);
    void syncNativeSize();

    BimbierasPlugin& plugin_;
    Theme theme_;
    State cached_;
    float cachedOuts_[kMaxOuts] = {};
    int selectedMacro_ = 0;
    juce::Point<int> lastNotifiedSize_;

    Content content_;
    juce::Label title_;
    juce::Label smoothingLabel_;
    juce::Slider smoothingSlider_;

    MacroPanel macroPanel_;
    OutPanel outPanel_;
    AssignmentPanel assignPanel_;
    MorphPanel morphPanel_;
    SnapshotPanel snapPanel_;
    NotesPanel notesPanel_;
    CurveEditor curveEditor_;

    juce::ComponentBoundsConstrainer constrainer_;
    juce::ResizableCornerComponent resizeCorner_;
};

} // namespace bimbieras
