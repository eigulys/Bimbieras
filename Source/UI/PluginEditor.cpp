#include "PluginEditor.h"

#include "BimbierasAssets.h"

#include <windows.h>

#include <cmath>

namespace bimbieras {

// Resize model (#9, Option 3): FL owns the outer frame and pushes the child
// client rect via WM_WINDOWPOSCHANGED. We do NOT auto-snap host resizes: any
// FHD_EditorResized notify makes FL re-fit (and cap) its frame, which ratcheted
// the window down to min and blocked edge-enlarge (FL-verified 2026-12-23).
// Host sizes are fit-scaled uniformly; the square aspect is kept only by the
// plugin-driven resize corner (constrainer) and the offscreen preview snap.
// FHD_EditorResized is sent only for corner-driven resizes, never host-follow.
// Accepted FL limitations (#9 closed 2026-12-23, see README "Žinoma FL riba:
// lango resize"): FL frame edge drag is non-functional (resize via the corner);
// off-aspect fit-scale can leave transient gray margins that self-heal on a
// corner re-drag. Do not reintroduce host auto-snap — it ratchets/caps the frame.
static constexpr juce::uint32 kGraceMs = 500;   // let FL adapt the frame after a corner resize

static bool offAspect(int w, int h)
{
    const double idealW = static_cast<double>(h) * (static_cast<double>(PluginEditor::kWidth)
                                                    / static_cast<double>(PluginEditor::kHeight));
    return std::abs(idealW - static_cast<double>(w)) > 1.0;
}

// Height-preserving square snap (R12-Q4), clamped to the size limits.
static juce::Point<int> snapSize(int h)
{
    const double aspect = static_cast<double>(PluginEditor::kWidth) / static_cast<double>(PluginEditor::kHeight);
    const int sw = juce::jlimit(PluginEditor::kMinWidth, PluginEditor::kMaxWidth,
                                static_cast<int>(std::lround(static_cast<double>(h) * aspect)));
    const int sh = juce::jlimit(PluginEditor::kMinHeight, PluginEditor::kMaxHeight,
                                static_cast<int>(std::lround(static_cast<double>(sw) / aspect)));
    return { sw, sh };
}

PluginEditor::PluginEditor(BimbierasPlugin& plugin)
    : plugin_(plugin),
      macroPanel_(plugin, [this](int m) { selectMacro(m); }),
      outPanel_(plugin),
      assignPanel_(plugin),
      morphPanel_(plugin),
      snapPanel_(plugin),
      notesPanel_(plugin),
      curveEditor_(plugin, [this] { curveEditor_.setVisible(false); }),
      resizeCorner_(this, &constrainer_, cornerDragging_)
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
    const int W = getWidth(), H = getHeight();

    // Offscreen (preview): no host frame to synchronise with, snap to square now
    // (keeps the E5 900x500 -> 700x700 verification). On-desktop host resizes are
    // NOT snapped — FL owns the frame; a snap notify ratchets it (see top note).
    if (!isOnDesktop() && offAspect(W, H)) {
        const juce::Point<int> t = snapSize(H);
        if (t.x != W || t.y != H) {
            setSize(t.x, t.y);
            return;
        }
    }

    // Uniform scale only, never stretch one axis. At a square host size the
    // centring offsets are sub-pixel (no dead margins); at an off-aspect host
    // size the content fit-scales (letterbox-free fit, not clipping).
    const int cw = getWidth(), ch = getHeight();
    const float s = juce::jmin(static_cast<float>(cw) / static_cast<float>(kWidth),
                               static_cast<float>(ch) / static_cast<float>(kHeight));
    const float ox = (static_cast<float>(cw) - kWidth * s) * 0.5f;
    const float oy = (static_cast<float>(ch) - kHeight * s) * 0.5f;
    content_.setTransform(juce::AffineTransform::scale(s).translated(ox, oy));
    content_.setBounds(0, 0, kWidth, kHeight);

    resizeCorner_.setBounds(cw - 16, ch - 16, 16, 16);

    // Notify FL only for the plugin-driven corner resize, never for host-follow
    // resizes: FHD_EditorResized makes FL re-fit/cap its frame (shrink ratchet +
    // blocked edge-enlarge). The corner constrainer keeps the aspect square.
    const juce::Point<int> size(cw, ch);
    if (isOnDesktop() && cornerDragging_ && size != lastNotifiedSize_) {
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
    if (cornerDragging_)
        return;   // active corner drag: don't revert the user's resize
    if (juce::Time::getMillisecondCounter() < pluginResizeGraceUntilMs_)
        return;   // corner resize just ended; give FL time to honour FHD_EditorResized
    HWND hwnd = reinterpret_cast<HWND>(getWindowHandle());
    if (hwnd == nullptr)
        return;
    RECT rc;
    if (GetClientRect(hwnd, &rc)) {
        const int w = rc.right - rc.left, h = rc.bottom - rc.top;
        if (w > 0 && h > 0 && (w != getWidth() || h != getHeight())) {
            // FL already knows this size (it set the client rect). Acknowledge it
            // so resized() won't echo FHD_EditorResized back — echoing made FL
            // re-fit its frame every 30 Hz tick, ratcheting the window down to min.
            lastNotifiedSize_ = { w, h };
            setSize(w, h);
        }
    }
}

void PluginEditor::timerCallback()
{
    plugin_.flushHostNotifications();

    const juce::uint32 now = juce::Time::getMillisecondCounter();
    if (cornerWasDragging_ && !cornerDragging_)
        pluginResizeGraceUntilMs_ = now + kGraceMs;   // corner released: let FL adapt
    cornerWasDragging_ = cornerDragging_;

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
