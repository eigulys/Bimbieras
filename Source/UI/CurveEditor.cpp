#include "CurveEditor.h"
#include "UI/Theme.h"

#include <cmath>

namespace bimbieras {

namespace {
// Grab tolerance in pixels (#5). The endpoint squares are drawn centred on the
// plot boundary, so half of each marker lies outside plot_ - the reach bonus is
// what makes them grabbable there.
constexpr float kGrabRadius = 8.f;
constexpr float kGrabEps = 0.1f;      // keeps the historical 8.1 px tolerance
constexpr float kEndpointGrab = 4.f;
} // namespace

CurveEditor::CurveEditor(BimbierasPlugin& plugin, std::function<void()> onClose)
    : plugin_(plugin), onClose_(std::move(onClose))
{
    title_.setFont(juce::Font(13.0f, juce::Font::bold));
    title_.setColour(juce::Label::textColourId, palette::text());
    addAndMakeVisible(title_);

    back_.setButtonText("< Back");
    back_.onClick = [this] { if (onClose_) onClose_(); };
    addAndMakeVisible(back_);

    gridToggle_.setButtonText("Grid: ON");
    gridToggle_.setTooltip("Snap points to the grid on both axes");
    gridToggle_.onClick = [this] {
        settings_.gridSnap = !settings_.gridSnap;
        gridToggle_.setButtonText(settings_.gridSnap ? "Grid: ON" : "Grid: OFF");
        sendGridSettings();
        repaint();
    };
    addAndMakeVisible(gridToggle_);

    divisions_.setSliderStyle(juce::Slider::LinearHorizontal);
    divisions_.setTextBoxStyle(juce::Slider::TextBoxRight, false, 30, 18);
    divisions_.setRange(2.0, 32.0, 1.0);
    divisions_.setTooltip("Grid divisions per axis");
    divisions_.onValueChange = [this] {
        settings_.gridDivisions = static_cast<int>(divisions_.getValue());
        sendGridSettings();
        repaint();
    };
    addAndMakeVisible(divisions_);

    // Global preset bank row (D8): selection never changes the curve by itself,
    // "Apply" copies the picked preset into this macro/row (R10-Q1: same name
    // overwrites, R10-Q2: delete is immediate, R10-Q3: name is typed inline).
    presetCombo_.setTooltip("Global curve presets (max 99), shared by every macro and row");
    presetCombo_.setTextWhenNothingSelected("Presets");
    presetCombo_.setTextWhenNoChoicesAvailable("No presets");
    addAndMakeVisible(presetCombo_);

    presetSave_.setButtonText("Save");
    presetSave_.setTooltip("Store this curve under a name (an existing name is overwritten)");
    presetSave_.onClick = [this] { enterSaveMode(); };
    addAndMakeVisible(presetSave_);

    presetApply_.setButtonText("Apply");
    presetApply_.setTooltip("Copy the selected preset into this assignment");
    presetApply_.onClick = [this] { applySelectedPreset(); };
    addAndMakeVisible(presetApply_);

    presetDelete_.setButtonText("Del");
    presetDelete_.setTooltip("Remove the selected preset from the bank");
    presetDelete_.onClick = [this] { deleteSelectedPreset(); };
    addAndMakeVisible(presetDelete_);

    presetName_.setFont(juce::Font(12.0f));
    presetName_.setInputRestrictions(CurvePresets::kMaxNameLength);
    presetName_.onReturnKey = [this] { commitSave(); };
    presetName_.onEscapeKey = [this] { exitSaveMode(); };
    addChildComponent(presetName_);

    presetOk_.setButtonText("Save");
    presetOk_.onClick = [this] { commitSave(); };
    addChildComponent(presetOk_);

    presetCancel_.setButtonText("Cancel");
    presetCancel_.onClick = [this] { exitSaveMode(); };
    addChildComponent(presetCancel_);

    setOpaque(true);
}

void CurveEditor::open(int macro, int assign, const Assignment& a, const Settings& st)
{
    macro_ = macro;
    assign_ = assign;
    settings_ = st;
    dragIndex_ = -1;
    presetHint_ = (a.pointCount >= 2) ? CurveCustom : a.curve;
    if (a.pointCount >= 2) {
        count_ = a.pointCount;
        for (int i = 0; i < count_; ++i)
            pts_[i] = a.points[i];
        // A curve saved before the boundary rules could hold an interior point
        // welded to the edge; normalize once on open so the picture and the
        // emitted value agree (#5).
        if (normalizeCurvePoints(pts_, count_))
            sendPoints();
    } else {
        // Materialize the stored shape (linear for new assignments; legacy
        // presets keep their sound) as freely editable breakpoints.
        count_ = generatePresetPoints(a.curve, pts_, kMaxCurvePoints);
        sendPoints();
    }
    title_.setText("Curve - Macro " + juce::String(macro + 1)
                   + " / Assign " + juce::String(assign + 1), juce::dontSendNotification);
    gridToggle_.setButtonText(settings_.gridSnap ? "Grid: ON" : "Grid: OFF");
    divisions_.setValue(settings_.gridDivisions, juce::dontSendNotification);
    presets_.load();
    refreshPresetList();
    exitSaveMode();
    repaint();
}

int CurveEditor::gridRowY() const
{
    return getHeight() - 26;
}

int CurveEditor::presetRowY() const
{
    return gridRowY() - 26;
}

void CurveEditor::resized()
{
    const int W = getWidth(), H = getHeight();
    title_.setBounds(8, 4, 250, 20);
    back_.setBounds(W - 70, 4, 62, 20);

    const int gy = gridRowY(), py = presetRowY();
    gridToggle_.setBounds(8, gy, 76, 20);
    divisions_.setBounds(92, gy, W - 102, 20);

    presetCombo_.setVisible(!saveMode_);
    presetSave_.setVisible(!saveMode_);
    presetApply_.setVisible(!saveMode_);
    presetDelete_.setVisible(!saveMode_);
    presetName_.setVisible(saveMode_);
    presetOk_.setVisible(saveMode_);
    presetCancel_.setVisible(saveMode_);

    if (saveMode_) {
        presetName_.setBounds(8, py, 200, 20);
        presetOk_.setBounds(214, py, 56, 20);
        presetCancel_.setBounds(276, py, 62, 20);
    } else {
        presetCombo_.setBounds(8, py, 150, 20);
        presetSave_.setBounds(164, py, 52, 20);
        presetApply_.setBounds(222, py, 56, 20);
        presetDelete_.setBounds(284, py, 46, 20);
    }

    plot_ = juce::Rectangle<int>(10, 30, W - 20, juce::jmax(40, py - 38));
    repaint();
}

void CurveEditor::paint(juce::Graphics& g)
{
    g.fillAll(palette::window());
    fillPanel(g, getLocalBounds().toFloat());
    fillWell(g, plot_.toFloat(), 2.f);

    const int div = settings_.gridDivisions;
    g.setColour(palette::panelBorder().withMultipliedAlpha(0.18f));
    for (int i = 1; i < div; ++i) {
        const float fx = static_cast<float>(i) / static_cast<float>(div);
        const int x = plot_.getX() + static_cast<int>(fx * plot_.getWidth());
        const int y = plot_.getBottom() - static_cast<int>(fx * plot_.getHeight());
        g.drawVerticalLine(x, static_cast<float>(plot_.getY()), static_cast<float>(plot_.getBottom()));
        g.drawHorizontalLine(y, static_cast<float>(plot_.getX()), static_cast<float>(plot_.getRight()));
    }
    g.setColour(palette::panelEdge());
    g.drawRect(plot_);

    if (count_ >= 2) {
        juce::Path path;
        path.startNewSubPath(toScreen(pts_[0]));
        for (int i = 1; i < count_; ++i)
            path.lineTo(toScreen(pts_[i]));
        g.setColour(palette::accent());
        g.strokePath(path, juce::PathStrokeType(2.0f));
    }

    for (int i = 0; i < count_; ++i) {
        const auto p = toScreen(pts_[i]);
        g.setColour(i == dragIndex_ ? juce::Colours::white : palette::metalHi());
        if (isEndpoint(i))
            g.fillRect(p.x - 3.f, p.y - 3.f, 6.f, 6.f);   // square = X pinned, Y free
        else
            g.fillEllipse(p.x - 4.f, p.y - 4.f, 8.f, 8.f);
    }

    g.setColour(palette::textDim());
    g.setFont(juce::Font(10.0f));
    g.drawText("click: add   drag: move   dbl-click: delete   edges: Y only",
               346, presetRowY(), juce::jmax(0, getWidth() - 354), 20, juce::Justification::right);
}

juce::Point<float> CurveEditor::toScreen(const CurvePoint& p) const
{
    return { static_cast<float>(plot_.getX()) + p.x * static_cast<float>(plot_.getWidth()),
             static_cast<float>(plot_.getBottom()) - p.y * static_cast<float>(plot_.getHeight()) };
}

CurvePoint CurveEditor::fromScreen(juce::Point<float> p) const
{
    CurvePoint out;
    out.x = (p.x - static_cast<float>(plot_.getX())) / static_cast<float>(plot_.getWidth());
    out.y = (static_cast<float>(plot_.getBottom()) - p.y) / static_cast<float>(plot_.getHeight());
    out.x = clamp01(out.x);
    out.y = clamp01(out.y);
    return out;
}

int CurveEditor::hitPoint(juce::Point<float> p, bool endpointPriority) const
{
    // Nearest point within the radius, so overlapping points stay reachable.
    // Endpoints get extra reach (#5): they sit exactly on the plot boundary,
    // where a click also lands on the marker's outer half. Double-click delete
    // drops the bonus so a point beside an endpoint still deletes itself.
    int best = -1;
    float bestDist = kGrabRadius + kGrabEps;   // caps interior reach at the old
                                               // 8.1 px; the endpoint bonus goes past it
    for (int i = 0; i < count_; ++i) {
        const float reach = (endpointPriority && isEndpoint(i)) ? kEndpointGrab : 0.f;
        const float d = toScreen(pts_[i]).getDistanceFrom(p) - reach;
        if (d < bestDist) {
            bestDist = d;
            best = i;
        }
    }
    return best;
}

void CurveEditor::applyGrid(CurvePoint& p) const
{
    if (!settings_.gridSnap)
        return;
    const float d = static_cast<float>(settings_.gridDivisions);
    p.x = std::round(p.x * d) / d;
    p.y = std::round(p.y * d) / d;
}

void CurveEditor::mouseDown(const juce::MouseEvent& e)
{
    const auto p = e.position.toFloat();
    // Hit-test BEFORE any bounds guard (#5): plot_ is an integer rectangle whose
    // right/bottom edge Rectangle::contains() excludes, and the endpoints sit
    // exactly on that edge - guarding first made them ungrabbable, so the same
    // click fell through and injected a near-boundary interior point that looked
    // like an endpoint but kept a residual X gap.
    const int idx = hitPoint(p);
    if (idx >= 0 && idx < count_) {
        dragIndex_ = idx;   // endpoints drag vertically too (D7)
        repaint();
        return;
    }
    if (!plot_.toFloat().contains(p))
        return;
    CurvePoint np = fromScreen(p);
    // The boundary strip never holds interior points (#5), so instead of being a
    // dead zone it pulls the nearest endpoint: a click anywhere on a vertical
    // wall drags that wall's endpoint Y, which is the range / inversion gesture.
    if (np.x < kCurveBoundaryGap || np.x > 1.f - kCurveBoundaryGap) {
        dragIndex_ = (np.x < kCurveBoundaryGap) ? 0 : count_ - 1;
        repaint();
        return;
    }
    if (count_ >= kMaxCurvePoints)
        return;
    applyGrid(np);
    if (np.x < kCurveBoundaryGap || np.x > 1.f - kCurveBoundaryGap)
        return;   // the snap pushed the click into the strip - that is an endpoint grab
    int at = 1;
    while (at < count_ - 1 && pts_[at].x < np.x)
        ++at;
    for (int i = count_; i > at; --i)
        pts_[i] = pts_[i - 1];
    pts_[at] = np;
    ++count_;
    dragIndex_ = at;
    presetHint_ = CurveCustom;
    sendPoints();
    repaint();
}

void CurveEditor::mouseDrag(const juce::MouseEvent& e)
{
    if (dragIndex_ < 0 || dragIndex_ >= count_)
        return;
    presetHint_ = CurveCustom;
    CurvePoint p = fromScreen(e.position.toFloat());
    if (isEndpoint(dragIndex_)) {
        // Only Y moves, which is the whole range control now that min/max are
        // gone (D6/D7). X is welded after the grid snap, so snapping can never
        // leave a residual gap beside the boundary (#5).
        applyGrid(p);
        p.x = (dragIndex_ == 0) ? 0.f : 1.f;
        pts_[dragIndex_] = p;
    } else {
        // Clamp -> snap -> clamp: grid rounding may push an interior point onto
        // a boundary, and the second clamp keeps it a visible segment away (#5).
        p.x = juce::jlimit(kCurveBoundaryGap, 1.f - kCurveBoundaryGap, p.x);
        applyGrid(p);
        p.x = juce::jlimit(kCurveBoundaryGap, 1.f - kCurveBoundaryGap, p.x);
        const float lo = pts_[dragIndex_ - 1].x + 0.001f;
        const float hi = pts_[dragIndex_ + 1].x - 0.001f;
        p.x = p.x < lo ? lo : (p.x > hi ? hi : p.x);
        pts_[dragIndex_] = p;
    }
    sendPoints();
    repaint();
}

void CurveEditor::mouseUp(const juce::MouseEvent&)
{
    dragIndex_ = -1;
    repaint();
}

void CurveEditor::mouseDoubleClick(const juce::MouseEvent& e)
{
    // Endpoints cannot be deleted - a curve always spans 0..1 (D7).
    const int idx = hitPoint(e.position.toFloat(), false);
    if (idx > 0 && idx < count_ - 1) {
        for (int i = idx; i < count_ - 1; ++i)
            pts_[i] = pts_[i + 1];
        --count_;
        dragIndex_ = -1;
        presetHint_ = CurveCustom;
        sendPoints();
        repaint();
    }
}

void CurveEditor::refreshPresetList()
{
    const int prev = presetCombo_.getSelectedId();
    presetCombo_.clear(juce::dontSendNotification);
    for (int i = 0; i < presets_.numEntries(); ++i) {
        if (const auto* en = presets_.entry(i))
            presetCombo_.addItem(en->name, i + 1);
    }
    presetCombo_.setSelectedId(prev, juce::dontSendNotification);
}

juce::String CurveEditor::suggestedPresetName() const
{
    if (const auto* en = presets_.entry(presetCombo_.getSelectedId() - 1))
        return en->name;
    if (presetHint_ != CurveCustom)
        return juce::String(curveName(presetHint_));
    return "Curve " + juce::String(presets_.numEntries() + 1);
}

void CurveEditor::enterSaveMode()
{
    saveMode_ = true;
    resized();
    presetName_.setText(suggestedPresetName(), juce::dontSendNotification);
    presetName_.grabKeyboardFocus();
    presetName_.selectAll();
}

void CurveEditor::exitSaveMode()
{
    saveMode_ = false;
    resized();
}

void CurveEditor::commitSave()
{
    if (!saveMode_)
        return;
    const juce::String name = presetName_.getText().trim();
    if (name.isEmpty()) {
        exitSaveMode();
        return;
    }
    if (presets_.isFull() && presets_.indexOf(name) < 0) {
        // Nothing is rewritten when the bank is full (PLAN E3-2).
        juce::AlertWindow::showMessageBoxAsync(
            juce::AlertWindow::WarningIcon, "Preset bank is full",
            "The bank holds " + juce::String(CurvePresets::kMaxEntries)
                + " curves. Delete one before saving a new name.",
            "OK", this, nullptr);
        return;
    }
    if (!presets_.addOrReplace(name, pts_, count_)) {
        juce::AlertWindow::showMessageBoxAsync(
            juce::AlertWindow::WarningIcon, "Could not save the preset",
            "Cannot write " + presets_.file().getFullPathName(), "OK", this, nullptr);
    }
    refreshPresetList();
    presetCombo_.setSelectedId(presets_.indexOf(name) + 1, juce::dontSendNotification);
    exitSaveMode();
}

void CurveEditor::applySelectedPreset()
{
    const auto* en = presets_.entry(presetCombo_.getSelectedId() - 1);
    if (en == nullptr || en->count < 2)
        return;
    count_ = juce::jmin(en->count, kMaxCurvePoints);
    for (int i = 0; i < count_; ++i)
        pts_[i] = en->pts[i];
    normalizeCurvePoints(pts_, count_);   // #5: exact boundary X, no sliver interiors
    dragIndex_ = -1;
    presetHint_ = CurveCustom;
    sendPoints();
    repaint();
}

void CurveEditor::deleteSelectedPreset()
{
    const int id = presetCombo_.getSelectedId();
    if (id <= 0)
        return;
    presets_.removeAt(id - 1);
    refreshPresetList();
    repaint();
}

void CurveEditor::sendPoints()
{
    Command c;
    c.type = CmdType::SetCurvePoints;
    c.a = macro_;
    c.b = assign_;
    c.ptCount = count_;
    for (int i = 0; i < count_; ++i)
        c.pts[i] = pts_[i];
    plugin_.uiCommand(c);
}

void CurveEditor::sendGridSettings()
{
    plugin_.uiSetSettings(settings_);
}

} // namespace bimbieras
