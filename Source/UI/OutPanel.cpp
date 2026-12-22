#include "OutPanel.h"
#include "UI/Theme.h"

namespace bimbieras {

OutPanel::OutPanel(BimbierasPlugin& plugin)
    : plugin_(plugin)
{
    label_.setText("Assignment points", juce::dontSendNotification);
    label_.setFont(juce::Font(12.0f));
    label_.setColour(juce::Label::textColourId, palette::text());
    addAndMakeVisible(label_);

    count_.setSliderStyle(juce::Slider::IncDecButtons);
    count_.setTextBoxStyle(juce::Slider::TextBoxLeft, true, 34, 22);
    count_.setRange(0.0, static_cast<double>(kMaxOuts), 1.0);
    count_.setTooltip("Active assignment points A1..N (sequential). Type a number or use the arrows.");
    count_.onValueChange = [this] {
        if (updating_)
            return;
        Command c;
        c.type = CmdType::SetOutCount;
        c.a = static_cast<int>(count_.getValue());
        plugin_.uiCommand(c);
    };
    addAndMakeVisible(count_);

    info_.setFont(juce::Font(11.0f));
    info_.setColour(juce::Label::textColourId, palette::textDim());
    info_.setTooltip("Link a target: right-click it -> Link to controller -> Internal controller -> Bimbieras A#.");
    addAndMakeVisible(info_);
}

void OutPanel::paint(juce::Graphics&)
{
    // Lives in the top bar: no panel background of its own.
}

void OutPanel::resized()
{
    label_.setBounds(0, 1, 108, 22);
    count_.setBounds(110, 0, 76, 24);
    info_.setBounds(190, 1, getWidth() - 190, 22);
}

void OutPanel::refresh(const State& s)
{
    const int n = activeCount(s.outActive);
    if (static_cast<int>(count_.getValue()) != n && !count_.hasKeyboardFocus(true)) {
        updating_ = true;
        count_.setValue(static_cast<double>(n), juce::dontSendNotification);
        updating_ = false;
    }
    info_.setText(n > 0 ? "A1..A" + juce::String(n) : juce::String("none"),
                  juce::dontSendNotification);
}

} // namespace bimbieras
