#include "PluginEditor.h"

#include "BimbierasAssets.h"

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

    content_.addAndMakeVisible(logo_);
    buildLogo();

    smoothingLabel_.setText("Smoothing (ms)", juce::dontSendNotification);
    smoothingLabel_.setFont(juce::Font(12.0f));
    smoothingLabel_.setColour(juce::Label::textColourId, palette::text());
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
    g.fillAll(palette::window());
}

// The SVG brand mark is embedded as binary data (D11) and rasterized once:
// painting 55 vector paths on every top-bar repaint would be wasteful, and a
// 4x raster still stays sharp at the largest allowed window (scale ~2.6).
void PluginEditor::buildLogo()
{
    const juce::String xml = juce::String::fromUTF8(BimbierasAssets::bimbieras_svg,
                                                    BimbierasAssets::bimbieras_svgSize);
    juce::XmlDocument doc(xml);
    std::unique_ptr<juce::XmlElement> root = doc.getDocumentElement();
    if (root == nullptr)
        return;   // missing/corrupt asset: the top bar simply stays empty
    std::unique_ptr<juce::Drawable> drawable = juce::Drawable::createFromSVG(*root);
    if (drawable == nullptr)
        return;

    const juce::Rectangle<float> b = drawable->getBounds().toFloat();
    if (b.getWidth() < 2.f || b.getHeight() < 2.f)
        return;

    const float scale = 640.f / b.getWidth();
    const int w = static_cast<int>(b.getWidth() * scale);
    const int h = static_cast<int>(b.getHeight() * scale);
    juce::Image img(juce::Image::ARGB, w, h, true);
    juce::Graphics g(img);
    drawable->setTransform(juce::AffineTransform::translation(-b.getX(), -b.getY()).scaled(scale));
    drawable->draw(g, 1.0f);
    logo_.setImage(std::move(img));
}

void PluginEditor::layoutBase()
{
    const int W = kWidth, H = kHeight;   // 760 x 760 (D10)

    logo_.setBounds(10, 4, 170, 36);
    outPanel_.setBounds(190, 8, 250, 24);
    smoothingLabel_.setBounds(448, 10, 96, 20);
    smoothingSlider_.setBounds(546, 6, 206, 26);

    macroPanel_.setBounds(8, 40, W - 16, 104);

    const int y = 148;
    const int colBottom = H - 8;
    const int assignW = 210;
    const int notesH = 132;
    // Left column: 12 assignment rows on top, note trigger compact below.
    assignPanel_.setBounds(8, y, assignW, 466);
    notesPanel_.setBounds(8, colBottom - notesH, assignW, notesH);
    // Right column: morph (A/B + auto strip) on top, snapshots fill the rest.
    morphPanel_.setBounds(226, y, 526, 96);
    snapPanel_.setBounds(226, 250, 526, colBottom - 250);

    curveEditor_.setBounds(0, 0, W, H);
}

void PluginEditor::resized()
{
    const double aspect = static_cast<double>(kWidth) / static_cast<double>(kHeight);
    int W = getWidth(), H = getHeight();

    // Aspect snap (D10) instead of letterboxing: keep the HEIGHT and shrink the
    // width to the content ratio (R12-Q4: the window must never grow past what
    // the user dragged). Clamped to the size limits, then re-derived.
    // snappedFrom_ is the loop guard - the same off-aspect size is only
    // corrected once, so a host that pushes the size back cannot start a fight.
    const double idealW = static_cast<double>(H) * aspect;
    if (std::abs(idealW - static_cast<double>(W)) > 1.0) {
        const juce::Point<int> incoming(W, H);
        if (incoming != snappedFrom_) {
            snappedFrom_ = incoming;
            const int w = juce::jlimit(kMinWidth, kMaxWidth, static_cast<int>(std::lround(idealW)));
            const int h = juce::jlimit(kMinHeight, kMaxHeight, static_cast<int>(std::lround(w / aspect)));
            if (w != W || h != H) {
                setSize(w, h);
                return;
            }
        }
    }

    // Uniform scale only, never stretch one axis. With the ratio matched the
    // centring offsets are sub-pixel, so there are no dead margins; if a host
    // refuses the snap the content still fits (fit-scale, not clipping).
    const int cw = getWidth(), ch = getHeight();
    const float s = juce::jmin(static_cast<float>(cw) / static_cast<float>(kWidth),
                               static_cast<float>(ch) / static_cast<float>(kHeight));
    const float ox = (static_cast<float>(cw) - kWidth * s) * 0.5f;
    const float oy = (static_cast<float>(ch) - kHeight * s) * 0.5f;
    content_.setTransform(juce::AffineTransform::scale(s).translated(ox, oy));
    content_.setBounds(0, 0, kWidth, kHeight);

    resizeCorner_.setBounds(cw - 16, ch - 16, 16, 16);

    const juce::Point<int> size(cw, ch);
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
