#include "SnapshotPanel.h"
#include "UI/Theme.h"

namespace bimbieras {

SnapshotPanel::SnapshotPanel(BimbierasPlugin& plugin)
    : plugin_(plugin)
{
    cached_ = makeDefaultState();

    title_.setText("Snapshots / Morph", juce::dontSendNotification);
    title_.setFont(juce::Font(13.0f, juce::Font::bold));
    title_.setColour(juce::Label::textColourId, palette::text());
    addAndMakeVisible(title_);

    freeView_.setButtonText("Free");
    freeView_.setTooltip("Free X/Y placement - drag the snapshot nodes");
    freeView_.setColour(juce::TextButton::buttonOnColourId, palette::accentDim());
    freeView_.onClick = [this] { setView(0); };
    addAndMakeVisible(freeView_);

    matrixView_.setButtonText("Matrix");
    matrixView_.setTooltip("Fixed 5x5 grid, snapshots in order (S1 top-left)");
    matrixView_.setColour(juce::TextButton::buttonOnColourId, palette::accentDim());
    matrixView_.onClick = [this] { setView(1); };
    addAndMakeVisible(matrixView_);

    add_.setButtonText("+");
    add_.setTooltip("New snapshot from the current macro positions");
    add_.onClick = [this] {
        Command c;
        c.type = CmdType::AddSnapshot;
        plugin_.uiCommand(c);
    };
    addAndMakeVisible(add_);

    saveTo_.setButtonText("Save to...");
    saveTo_.setTooltip("Save the current macros into a chosen snapshot");
    saveTo_.onClick = [this] { saveToMenu(); };
    addAndMakeVisible(saveTo_);

    update_.setButtonText("Update");
    update_.setTooltip("Overwrite the selected snapshot with the current macros");
    update_.onClick = [this] {
        if (selected_ >= 0) {
            Command c;
            c.type = CmdType::CaptureSnapshot;
            c.a = selected_;
            plugin_.uiCommand(c);
        }
    };
    addAndMakeVisible(update_);

    remove_.setButtonText("Delete");
    remove_.setTooltip("Delete the selected snapshot");
    remove_.onClick = [this] { confirmRemove(); };
    addAndMakeVisible(remove_);
}

void SnapshotPanel::paint(juce::Graphics& g)
{
    fillPanel(g, getLocalBounds().toFloat());

    const auto surf = surfaceBounds();
    fillWell(g, surf, 2.f);

    // Faint 5x5 grid so both views share the same visual frame.
    g.setColour(palette::panelBorder().withMultipliedAlpha(0.14f));
    for (int i = 1; i < kMatrixSide; ++i) {
        const float fx = surf.getX() + surf.getWidth() * (static_cast<float>(i) / kMatrixSide);
        const float fy = surf.getY() + surf.getHeight() * (static_cast<float>(i) / kMatrixSide);
        g.drawLine(fx, surf.getY(), fx, surf.getBottom(), 1.f);
        g.drawLine(surf.getX(), fy, surf.getRight(), fy, 1.f);
    }
    g.setColour(palette::panelEdge().withMultipliedAlpha(0.8f));
    g.drawRect(surf.toNearestInt(), 1);

    g.setFont(juce::Font(10.0f));
    if (cached_.settings.morphView == 1) {
        for (int i = 0; i < kMaxSnapshots; ++i) {
            const auto r = cellRect(i).reduced(2.f);
            const bool on = (cached_.snapshotActive & (1u << i)) != 0;
            const bool sel = i == selected_;
            if (on) {
                g.setColour(sel ? palette::accent().withMultipliedAlpha(0.22f)
                                : palette::cellIdle());
                g.fillRoundedRectangle(r, 3.f);
                g.setColour(sel ? palette::accent()
                                : palette::wellBorder().withMultipliedAlpha(0.7f));
                g.drawRoundedRectangle(r, 3.f, 1.f);
                g.setColour(sel ? palette::text() : palette::textDim());
                g.drawText("S" + juce::String(i + 1), r.toNearestInt(), juce::Justification::centred);
            } else {
                g.setColour(palette::panelBorder().withMultipliedAlpha(0.15f));
                g.drawRoundedRectangle(r, 3.f, 1.f);
            }
        }
    } else {
        for (int i = 0; i < kMaxSnapshots; ++i) {
            if ((cached_.snapshotActive & (1u << i)) == 0)
                continue;
            const auto p = toScreen(cached_.snapshots[i].x, cached_.snapshots[i].y);
            const bool sel = i == selected_;
            if (sel) {
                g.setGradientFill(juce::ColourGradient(palette::accent().withMultipliedAlpha(0.45f),
                                                       p.x, p.y,
                                                       palette::accent().withAlpha(0.f),
                                                       p.x + 14.f, p.y, true));
                g.fillEllipse(p.x - 14.f, p.y - 14.f, 28.f, 28.f);
            }
            g.setColour(sel ? palette::accent() : palette::textDim());
            g.fillEllipse(p.x - 6.f, p.y - 6.f, 12.f, 12.f);
            g.setColour(palette::text());
            g.drawText("S" + juce::String(i + 1),
                       static_cast<int>(p.x) + 8, static_cast<int>(p.y) - 7, 30, 14,
                       juce::Justification::left);
        }
    }

    // The morph cursor lives only in the Free view; Matrix hides it (D5).
    if (cached_.settings.morphView == 0) {
        const auto c = toScreen(cached_.morphX, cached_.morphY);
        g.setColour(palette::accent());
        g.drawEllipse(c.x - 6.f, c.y - 6.f, 12.f, 12.f, 1.5f);
        g.drawLine(c.x - 11.f, c.y, c.x + 11.f, c.y, 1.0f);
        g.drawLine(c.x, c.y - 11.f, c.x, c.y + 11.f, 1.0f);
    }
}

void SnapshotPanel::resized()
{
    title_.setBounds(8, 4, getWidth() - 116, 18);
    freeView_.setBounds(getWidth() - 108, 4, 48, 18);
    matrixView_.setBounds(getWidth() - 56, 4, 50, 18);
    const int by = getHeight() - 26;
    add_.setBounds(8, by, 26, 22);
    saveTo_.setBounds(40, by, 76, 22);
    update_.setBounds(122, by, 64, 22);
    remove_.setBounds(getWidth() - 72, by, 64, 22);   // right edge = surface right edge
}

juce::Rectangle<float> SnapshotPanel::surfaceBounds() const
{
    return juce::Rectangle<float>(8.f, 26.f,
                                  static_cast<float>(getWidth() - 16),
                                  static_cast<float>(getHeight() - 26 - 32));
}

juce::Point<float> SnapshotPanel::toScreen(float x, float y) const
{
    const auto s = surfaceBounds();
    return { s.getX() + x * s.getWidth(), s.getBottom() - y * s.getHeight() };
}

void SnapshotPanel::fromScreen(juce::Point<float> p, float& x, float& y) const
{
    const auto s = surfaceBounds();
    x = clamp01((p.x - s.getX()) / s.getWidth());
    y = clamp01((s.getBottom() - p.y) / s.getHeight());
}

juce::Rectangle<float> SnapshotPanel::cellRect(int slot) const
{
    const auto s = surfaceBounds();
    const float cw = s.getWidth() / static_cast<float>(kMatrixSide);
    const float ch = s.getHeight() / static_cast<float>(kMatrixSide);
    const int col = slot % kMatrixSide, row = slot / kMatrixSide;
    return { s.getX() + col * cw, s.getY() + row * ch, cw, ch };
}

int SnapshotPanel::nodeAt(juce::Point<float> p) const
{
    for (int i = 0; i < kMaxSnapshots; ++i) {
        if ((cached_.snapshotActive & (1u << i)) == 0)
            continue;
        if (toScreen(cached_.snapshots[i].x, cached_.snapshots[i].y).getDistanceFrom(p) <= 10.f)
            return i;
    }
    return -1;
}

int SnapshotPanel::cellAt(juce::Point<float> p) const
{
    for (int i = 0; i < kMaxSnapshots; ++i) {
        if ((cached_.snapshotActive & (1u << i)) == 0)
            continue;
        if (cellRect(i).contains(p))
            return i;
    }
    return -1;
}

void SnapshotPanel::mouseDown(const juce::MouseEvent& e)
{
    moved_ = false;
    dragNode_ = -1;
    dragCursor_ = false;
    pressSlot_ = -1;

    if (e.mods.isPopupMenu()) {
        // Morph X/Y are automatable params: expose the FL menu on right-click.
        juce::PopupMenu m;
        m.addItem(1, "Morph X - link / automate");
        m.addItem(2, "Morph Y - link / automate");
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this),
            [this](int r) {
                if (r == 1) plugin_.uiShowParamMenu(ParamMorphX);
                else if (r == 2) plugin_.uiShowParamMenu(ParamMorphY);
            });
        return;
    }

    const bool matrix = cached_.settings.morphView == 1;

    const auto surf = surfaceBounds();
    if (!surf.contains(e.position))
        return;
    const auto p = e.position;

    if (matrix) {
        // Matrix is a snapshot picker: the morph cursor is hidden and not
        // draggable here (D5); a cell click recalls instantly (engine side).
        const int slot = cellAt(p);
        if (slot >= 0) {
            selected_ = slot;
            pressSlot_ = slot;
            repaint();
        }
        return;
    }

    const auto c = toScreen(cached_.morphX, cached_.morphY);
    if (c.getDistanceFrom(p) <= 10.f) {
        dragCursor_ = true;
        return;
    }
    const int slot = nodeAt(p);
    if (slot >= 0) {
        selected_ = slot;
        pressSlot_ = slot;
        dragNode_ = slot;   // may become a drag; a plain click recalls
        repaint();
        return;
    }
    // Empty area: jump the morph cursor here and drag it.
    float x, y;
    fromScreen(p, x, y);
    plugin_.uiSetMorphXY(x, y);
    dragCursor_ = true;
}

void SnapshotPanel::mouseDrag(const juce::MouseEvent& e)
{
    // Matrix has no draggable cursor/nodes (D5); a cell is a pure click target.
    if (cached_.settings.morphView == 1)
        return;
    moved_ = true;
    float x, y;
    fromScreen(e.position, x, y);
    if (dragCursor_) {
        plugin_.uiSetMorphXY(x, y);
    } else if (dragNode_ >= 0 && cached_.settings.morphView == 0) {
        Command c;
        c.type = CmdType::SetSnapshotPos;
        c.a = dragNode_;
        c.x = x;
        c.y = y;
        plugin_.uiCommand(c);
    }
}

void SnapshotPanel::mouseUp(const juce::MouseEvent&)
{
    if (!moved_ && pressSlot_ >= 0)
        clickSlot(pressSlot_);
    dragNode_ = -1;
    dragCursor_ = false;
    pressSlot_ = -1;
}

void SnapshotPanel::clickSlot(int slot)
{
    selected_ = slot;
    Command c;
    if (cached_.armedScene >= 0) {
        // An armed Load A/B consumes this snapshot into that scene.
        c.type = CmdType::SetFaderAB;
        c.a = cached_.armedScene == 0 ? slot : -1;
        c.b = cached_.armedScene == 1 ? slot : -1;
    } else {
        c.type = CmdType::RecallSnapshot;
        c.a = slot;
    }
    plugin_.uiCommand(c);
    repaint();
}

void SnapshotPanel::setView(int view)
{
    Settings st = cached_.settings;
    st.morphView = view;
    plugin_.uiSetSettings(st);
}

void SnapshotPanel::saveToMenu()
{
    juce::PopupMenu m;
    for (int i = 0; i < kMaxSnapshots; ++i)
        if (cached_.snapshotActive & (1u << i))
            m.addItem(i + 1, "S" + juce::String(i + 1));
    if (m.getNumItems() == 0)
        return;
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&saveTo_),
        [this](int result) {
            if (result > 0) {
                Command c;
                c.type = CmdType::CaptureSnapshot;
                c.a = result - 1;
                plugin_.uiCommand(c);
            }
        });
}

void SnapshotPanel::refresh(const State& s)
{
    cached_ = s;
    if (s.snapshotActive != lastMask_) {
        lastMask_ = s.snapshotActive;
        add_.setVisible(activeCount(s.snapshotActive) < kMaxSnapshots);
    }
    if ((s.snapshotActive & (1u << selected_)) == 0)
        selected_ = firstActiveSlot(s.snapshotActive, kMaxSnapshots);

    const bool hasSel = selected_ >= 0 && (s.snapshotActive & (1u << selected_));
    update_.setEnabled(hasSel);
    remove_.setEnabled(hasSel);
    saveTo_.setEnabled(activeCount(s.snapshotActive) > 0);
    freeView_.setToggleState(s.settings.morphView == 0, juce::dontSendNotification);
    matrixView_.setToggleState(s.settings.morphView == 1, juce::dontSendNotification);
    repaint();
}

void SnapshotPanel::confirmRemove()
{
    if (selected_ < 0)
        return;
    juce::AlertWindow::showOkCancelBox(
        juce::MessageBoxIconType::WarningIcon, "Delete snapshot",
        "Delete snapshot S" + juce::String(selected_ + 1) + "?",
        "Delete", "Cancel", nullptr,
        juce::ModalCallbackFunction::create([this](int result) {
            if (result == 1) {
                Command c;
                c.type = CmdType::RemoveSnapshot;
                c.a = selected_;
                plugin_.uiCommand(c);
            }
        }));
}

} // namespace bimbieras