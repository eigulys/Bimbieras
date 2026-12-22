#include "MacroPanel.h"
#include "UI/Theme.h"

namespace bimbieras {

MacroPanel::MacroPanel(BimbierasPlugin& plugin, std::function<void(int)> onSelect)
    : plugin_(plugin), onSelect_(std::move(onSelect))
{
    for (int i = 0; i < kMaxMacros; ++i) {
        knobs_[i].setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        knobs_[i].setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        knobs_[i].setRange(0.0, 1.0, 0.001);
        knobs_[i].setDoubleClickReturnValue(true, 0.0);
        knobs_[i].addListener(this);
        knobs_[i].setTooltip("Macro " + juce::String(i + 1) + " - right-click to link / automate");
        knobs_[i].onContextMenu = [this, i] { plugin_.uiShowParamMenu(i); };
        addAndMakeVisible(knobs_[i]);

        labels_[i].setButtonText("M" + juce::String(i + 1));
        labels_[i].setColour(juce::TextButton::textColourOffId, palette::text());
        labels_[i].onClick = [this, i] { if (onSelect_) onSelect_(i); };
        addAndMakeVisible(labels_[i]);

        // LED = macro activator (D2): a lamp that replaces the old "I" button.
        // Deactivating keeps assignments and FL links; the knob stays draggable.
        leds_[i].setTooltip("Activate / deactivate this macro (assignments and FL links are kept)");
        leds_[i].onClick = [this, i] { toggleMacro(i); };
        addAndMakeVisible(leds_[i]);
    }
}

void MacroPanel::paint(juce::Graphics& g)
{
    fillPanel(g, getLocalBounds().toFloat());

    // Subtle cell highlight marks the macro whose assignments are shown.
    const int pitch = (getWidth() - 16) / kMaxMacros;
    if (selected_ >= 0 && selected_ < kMaxMacros) {
        const juce::Rectangle<float> cell(static_cast<float>(8 + selected_ * pitch), 2.f,
                                          static_cast<float>(pitch - 2), static_cast<float>(getHeight() - 4));
        g.setColour(palette::accent().withMultipliedAlpha(0.10f));
        g.fillRoundedRectangle(cell, 5.f);
        g.setColour(palette::accent().withMultipliedAlpha(0.55f));
        g.drawRoundedRectangle(cell, 5.f, 1.f);
    }
}

void MacroPanel::resized()
{
    const int pitch = (getWidth() - 16) / kMaxMacros;
    const int knob = juce::jmin(pitch - 6, 68);
    for (int i = 0; i < kMaxMacros; ++i) {
        const int x = 8 + i * pitch;
        knobs_[i].setBounds(x + (pitch - knob) / 2, 14, knob, knob);
        labels_[i].setBounds(x, 14 + knob + 2, pitch - 4, 18);
        leds_[i].setBounds(x + pitch - 20, 2, 16, 16);
    }
}

void MacroPanel::setSelected(int m)
{
    selected_ = m;
    for (int i = 0; i < kMaxMacros; ++i)
        labels_[i].setColour(juce::TextButton::textColourOffId,
                             i == m ? palette::accent() : palette::text());
    repaint();
}

void MacroPanel::refresh(const State& s)
{
    lastMask_ = s.macroActive;
    for (int i = 0; i < kMaxMacros; ++i) {
        const bool on = (s.macroActive & (1u << i)) != 0;
        leds_[i].setOn(on);
        // Inactive macro: greyed lamp + knob, dragging still edits the stored value.
        knobs_[i].setAlpha(on ? 1.0f : 0.45f);
        if (std::abs(knobs_[i].getValue() - s.macros[i]) > 1e-4)
            knobs_[i].setValue(s.macros[i], juce::dontSendNotification);
    }
}

void MacroPanel::sliderValueChanged(juce::Slider* s)
{
    for (int i = 0; i < kMaxMacros; ++i)
        if (s == &knobs_[i]) {
            plugin_.uiSetMacro(i, static_cast<float>(s->getValue()));
            return;
        }
}

void MacroPanel::sliderDragStarted(juce::Slider* s)
{
    for (int i = 0; i < kMaxMacros; ++i)
        if (s == &knobs_[i] && onSelect_)
            onSelect_(i);
}

void MacroPanel::toggleMacro(int i)
{
    const bool nowOn = (lastMask_ & (1u << i)) == 0;
    Command c;
    c.type = CmdType::SetMacroActive;
    c.a = i;
    c.x = nowOn ? 1.f : 0.f;
    plugin_.uiCommand(c);
    if (nowOn && onSelect_)
        onSelect_(i);
}

} // namespace bimbieras
