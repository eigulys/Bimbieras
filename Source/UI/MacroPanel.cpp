#include "MacroPanel.h"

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
        knobs_[i].setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xff9fd66b));
        knobs_[i].setColour(juce::Slider::thumbColourId, juce::Colour(0xffd0d0d0));
        knobs_[i].setTooltip("Macro " + juce::String(i + 1) + " - right-click to link / automate");
        knobs_[i].onContextMenu = [this, i] { plugin_.uiShowParamMenu(i); };
        addChildComponent(knobs_[i]);

        labels_[i].setButtonText("M" + juce::String(i + 1));
        labels_[i].setColour(juce::TextButton::textColourOffId, juce::Colours::lightgrey);
        labels_[i].onClick = [this, i] { if (onSelect_) onSelect_(i); };
        addChildComponent(labels_[i]);

        remove_[i].setButtonText("x");
        remove_[i].setColour(juce::TextButton::textColourOffId, juce::Colour(0xffcc7777));
        remove_[i].setTooltip("Remove this macro");
        remove_[i].onClick = [this, i] { confirmRemove(i); };
        addChildComponent(remove_[i]);
    }
    add_.setButtonText("+");
    add_.onClick = [this] {
        Command c;
        c.type = CmdType::AddMacro;
        plugin_.uiCommand(c);
    };
    addAndMakeVisible(add_);
}

void MacroPanel::paint(juce::Graphics& g)
{
    g.setColour(juce::Colour(0xff3a3a3e));
    g.fillRoundedRectangle(getLocalBounds().toFloat(), 6.0f);

    // Subtle cell highlight marks the macro whose assignments are shown.
    const int pitch = (getWidth() - 16 - 34) / kMaxMacros;
    if (selected_ >= 0 && selected_ < kMaxMacros) {
        g.setColour(juce::Colour(0xff34343a));
        g.fillRoundedRectangle(static_cast<float>(8 + selected_ * pitch), 2.f,
                               static_cast<float>(pitch - 2), static_cast<float>(getHeight() - 4), 5.f);
    }
}

void MacroPanel::resized()
{
    const int pitch = (getWidth() - 16 - 34) / kMaxMacros;
    const int knob = juce::jmin(pitch - 12, 64);
    for (int i = 0; i < kMaxMacros; ++i) {
        const int x = 8 + i * pitch;
        knobs_[i].setBounds(x + (pitch - knob) / 2, 16, knob, knob);
        labels_[i].setBounds(x, 16 + knob + 2, pitch - 4, 18);
        remove_[i].setBounds(x + pitch - 18, 2, 16, 16);
    }
    add_.setBounds(8 + kMaxMacros * pitch, getHeight() / 2 - 15, 30, 30);
}

void MacroPanel::setSelected(int m)
{
    selected_ = m;
    for (int i = 0; i < kMaxMacros; ++i)
        labels_[i].setColour(juce::TextButton::textColourOffId,
                             i == m ? juce::Colour(0xff9fd66b) : juce::Colours::lightgrey);
    repaint();
}

void MacroPanel::refresh(const State& s)
{
    if (s.macroActive != lastMask_) {
        lastMask_ = s.macroActive;
        for (int i = 0; i < kMaxMacros; ++i) {
            const bool on = (s.macroActive & (1u << i)) != 0;
            knobs_[i].setVisible(on);
            labels_[i].setVisible(on);
            remove_[i].setVisible(on);
        }
        add_.setVisible(activeCount(s.macroActive) < kMaxMacros);
    }
    for (int i = 0; i < kMaxMacros; ++i)
        if (s.macroActive & (1u << i))
            if (std::abs(knobs_[i].getValue() - s.macros[i]) > 1e-4)
                knobs_[i].setValue(s.macros[i], juce::dontSendNotification);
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

void MacroPanel::confirmRemove(int i)
{
    juce::AlertWindow::showOkCancelBox(
        juce::MessageBoxIconType::WarningIcon, "Remove macro",
        "Remove Macro " + juce::String(i + 1) + "? Its assignments will be cleared.",
        "Remove", "Cancel", nullptr,
        juce::ModalCallbackFunction::create([this, i](int result) {
            if (result == 1) {
                Command c;
                c.type = CmdType::RemoveMacro;
                c.a = i;
                plugin_.uiCommand(c);
            }
        }));
}

} // namespace bimbieras