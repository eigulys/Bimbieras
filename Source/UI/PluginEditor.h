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
// A host window with a different ratio is snapped back to the content aspect
// (round 9, D10) instead of being letterboxed.
class PluginEditor : public juce::Component, private juce::Timer {
public:
    explicit PluginEditor(BimbierasPlugin& plugin);
    ~PluginEditor() override;

    void paint(juce::Graphics& g) override;
    void resized() override;

    // Dev-only hook for BimbierasPreview (renders the curve overlay offscreen);
    // the plugin itself reaches the editor through AssignmentPanel's row lamp.
    void showCurveEditorForPreview(int macro, int row, bool presetSaveRow = false);

    static constexpr int kWidth  = 760;
    static constexpr int kHeight = 760;
    static constexpr int kMinWidth  = 700;
    static constexpr int kMinHeight = 700;
    static constexpr int kMaxWidth  = 2000;
    static constexpr int kMaxHeight = 2000;

private:
    struct Content : juce::Component {
        std::function<void()> onResized;
        void resized() override { if (onResized) onResized(); }
    };

    // Brand mark (D11): the embedded SVG is rasterized once at construction and
    // then drawn aspect-fit, so repainting the top bar stays cheap.
    struct LogoBox : juce::Component {
        void setImage(juce::Image img) { image_ = std::move(img); repaint(); }
        void paint(juce::Graphics& g) override
        {
            if (image_.isValid())
                g.drawImage(image_, getLocalBounds().toFloat(), juce::RectanglePlacement::centred);
        }
    private:
        juce::Image image_;
    };

    // ResizableCornerComponent that reports its drag so syncNativeSize() can
    // pause while the user is actively resizing (otherwise the 30 Hz client-rect
    // sync reverts every corner-drag tick and the drag appears to do nothing).
    struct ResizeCorner : juce::ResizableCornerComponent {
        ResizeCorner(juce::Component* c, juce::ComponentBoundsConstrainer* con, bool& dragging)
            : juce::ResizableCornerComponent(c, con), dragging_(dragging) {}
        void mouseDown(const juce::MouseEvent& e) override
        {
            dragging_ = true;
            juce::ResizableCornerComponent::mouseDown(e);
        }
        void mouseUp(const juce::MouseEvent& e) override
        {
            juce::ResizableCornerComponent::mouseUp(e);
            dragging_ = false;
        }
        bool& dragging_;
    };

    void timerCallback() override;
    void selectMacro(int m);
    void layoutBase();
    void openCurve(int k);
    void syncNativeSize();
    void buildLogo();

    BimbierasPlugin& plugin_;
    Theme theme_;
    State cached_;
    float cachedOuts_[kMaxOuts] = {};
    int selectedMacro_ = 0;
    juce::Point<int> lastNotifiedSize_ { kWidth, kHeight };   // ctor default: don't echo it to FL
    bool cornerDragging_ = false;    // ResizeCorner drag in progress (pause native sync)
    bool cornerWasDragging_ = false;
    juce::uint32 pluginResizeGraceUntilMs_ = 0; // suppress native sync while FL adapts

    Content content_;
    LogoBox logo_;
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
    ResizeCorner resizeCorner_;
};

} // namespace bimbieras
