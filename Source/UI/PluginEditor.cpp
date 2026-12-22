#include "PluginEditor.h"

#include <windows.h>

#include <cmath>

namespace bimbieras {

PluginEditor::PluginEditor(BimbierasPlugin& plugin)
    : plugin_(plugin),
      macroPanel_(plugin, [this](int m) { selectMacro(m); }),
      outPanel_(plugin),
      assignPanel_(plugin),
      morphPanel_(plugin),
      snapPanel_(plugin),
      notesPanel_(plugin),
      curveEditor_(plugin, [this] { curveEditor_.setVisible(false); }),
      resizeCorner_(this, &constrainer_)
{
    cached_ = makeDefaultState();
    setLookAndFeel(&theme_);

    title_.setText("BIMBIERAS", juce::dontSendNotification);
    title_.setFont(juce::Font(18.0f, juce::Font::bold));
    title_.setColour(juce::Label::textColourId, juce::Colour(0xff9fd66b));
    content_.addAndMakeVisible(title_);

    smoothingLabel_.setText("Smoothing (ms)", juce::dontSendNotification);
    smoothingLabel_.setFont(juce::Font(12.0f));
    smoothingLabel_.setColour(juce::Label::textColourId, juce::Colours::lightgrey);
    content_.addAndMakeVisible(smoothingLabel_);

    smoothingSlider_.setRange(0.0, 3000.0, 1.0);
    smoothingSlider_.setSkewFactorFromMidPoint(100.0);   // fine control at the low end
    smoothingSlider_.setSliderStyle(juce::Slider::LinearHorizontal);
    smoothingSlider_.setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 20);
    smoothingSlider_.setValue(10.0, juce::dontSendNotification);
    smoothingSlider_.setTooltip("X/Y morph smoothing, 0 = off, max 3000 ms. Macro knobs and the A/B fader stay real-time.");
    smoothingSlider_.onValueChange = [this] {
        Settings st = cached_.settings;
        st.smoothingMs = static_cast<float>(smoothingSlider_.getValue());
        plugin_.uiSetSettings(st);
    };
    content_.addAndMakeVisible(smoothingSlider_);

    content_.addAndMakeVisible(macroPanel_);
    content_.addAndMakeVisible(outPanel_);
    content_.addAndMakeVisible(assignPanel_);
    content_.addAndMakeVisible(morphPanel_);
    content_.addAndMakeVisible(snapPanel_);
    content_.addAndMakeVisible(notesPanel_);
    content_.addChildComponent(curveEditor_);

    assignPanel_.setOnEditCurve([this](int k) { openCurve(k); });
    content_.onResized = [this] { layoutBase(); };
    addAndMakeVisible(content_);

    constrainer_.setSizeLimits(kMinWidth, kMinHeight, kMaxWidth, kMaxHeight);
    constrainer_.setFixedAspectRatio(static_cast<double>(kWidth) / static_cast<double>(kHeight));
    addAndMakeVisible(resizeCorner_);

    // Opaque is required: without it JUCE addToDesktop creates a layered/transparent
    // window and the FL host shows through (ModulatorX sets this too).
    setOpaque(true);
    setWantsKeyboardFocus(true);
    setSize(kWidth, kHeight);
    startTimerHz(30);
}

PluginEditor::~PluginEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void PluginEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff2d2d30));
}

void PluginEditor::layoutBase()
{
    const int W = kWidth, H = kHeight;

    title_.setBounds(10, 6, 120, 28);
    outPanel_.setBounds(140, 8, 250, 24);
    smoothingLabel_.setBounds(W - 352, 10, 92, 20);
    smoothingSlider_.setBounds(W - 258, 6, 248, 26);

    macroPanel_.setBounds(8, 40, W - 16, 104);

    const int y = 148;
    const int colBottom = H - 8;
    const int assignW = 210;
    const int notesH = 132;
    // Left column: assignments on top, note trigger compact below (Next 2).
    assignPanel_.setBounds(8, y, assignW, colBottom - y - notesH - 6);
    notesPanel_.setBounds(8, colBottom - notesH, assignW, notesH);
    // Right column: morph (A/B + auto strip) on top, snapshots fill the rest.
    const int mx = 8 + assignW + 8;
    const int mw = W - 8 - mx;
    const int morphH = 96;
    morphPanel_.setBounds(mx, y, mw, morphH);
    snapPanel_.setBounds(mx, y + morphH + 6, mw, colBottom - (y + morphH + 6));

    curveEditor_.setBounds(0, 0, W, H);
}

void PluginEditor::resized()
{
    const int W = getWidth(), H = getHeight();

    // Uniform scale only: never stretch one axis independently.
    const float s = juce::jmin(static_cast<float>(W) / static_cast<float>(kWidth),
                               static_cast<float>(H) / static_cast<float>(kHeight));
    const float ox = (static_cast<float>(W) - kWidth * s) * 0.5f;
    const float oy = (static_cast<float>(H) - kHeight * s) * 0.5f;
    content_.setTransform(juce::AffineTransform::scale(s).translated(ox, oy));
    content_.setBounds(0, 0, kWidth, kHeight);

    resizeCorner_.setBounds(W - 16, H - 16, 16, 16);

    const juce::Point<int> size(W, H);
    if (isOnDesktop() && size != lastNotifiedSize_) {
        lastNotifiedSize_ = size;
        plugin_.uiEditorResized();
    }
}

void PluginEditor::selectMacro(int m)
{
    selectedMacro_ = m;
    macroPanel_.setSelected(m);
    assignPanel_.setMacro(m);
}

void PluginEditor::openCurve(int k)
{
    if (k < 0 || k >= cached_.assignCount[selectedMacro_])
        return;
    curveEditor_.open(selectedMacro_, k, cached_.assigns[selectedMacro_][k], cached_.settings);
    curveEditor_.setVisible(true);
    curveEditor_.toFront(true);
}

void PluginEditor::showCurveEditorForPreview(int macro, int row, bool presetSaveRow)
{
    State s;
    float outs[kMaxOuts];
    if (plugin_.uiReadState(s, outs))
        cached_ = s;
    if (macro >= 0 && macro < kMaxMacros)
        selectMacro(macro);
    openCurve(row);
    if (presetSaveRow)
        curveEditor_.showPresetSaveRow();
}

void PluginEditor::syncNativeSize()
{
    if (!isOnDesktop())
        return;
    HWND hwnd = reinterpret_cast<HWND>(getWindowHandle());
    if (hwnd == nullptr)
        return;
    RECT rc;
    if (GetClientRect(hwnd, &rc)) {
        const int w = rc.right - rc.left, h = rc.bottom - rc.top;
        if (w > 0 && h > 0 && (w != getWidth() || h != getHeight()))
            setSize(w, h);
    }
}

void PluginEditor::timerCallback()
{
    plugin_.flushHostNotifications();
    syncNativeSize();

    State s;
    float outs[kMaxOuts];
    if (!plugin_.uiReadState(s, outs))
        return;
    cached_ = s;
    std::memcpy(cachedOuts_, outs, sizeof(outs));

    // All 10 macro cells stay visible and selectable, active or not (D2).
    if (selectedMacro_ < 0 || selectedMacro_ >= kMaxMacros)
        selectedMacro_ = 0;

    macroPanel_.refresh(s);
    outPanel_.refresh(s);
    assignPanel_.refresh(s);
    morphPanel_.refresh(s);
    snapPanel_.refresh(s);
    notesPanel_.refresh(s, plugin_.lastNote(), plugin_.lastVel());

    if (std::abs(smoothingSlider_.getValue() - s.settings.smoothingMs) > 0.5)
        smoothingSlider_.setValue(s.settings.smoothingMs, juce::dontSendNotification);
}

} // namespace bimbieras
