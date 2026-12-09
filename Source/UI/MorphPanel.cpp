#include "MorphPanel.h"

namespace bimbieras {

MorphPanel::MorphPanel(BimbierasPlugin& plugin)
    : plugin_(plugin)
{
    title_.setText("Morph A - B", juce::dontSendNotification);
    title_.setFont(juce::Font(13.0f, juce::Font::bold));
    title_.setColour(juce::Label::textColourId, juce::Colours::lightgrey);
    addAndMakeVisible(title_);

    auto setupLoad = [this](MenuButton& b, const char* text, int scene, int param) {
        b.setButtonText(text);
        b.setTooltip("Arm, then click a snapshot (or play a note) to load it here. Press again to cancel. Right-click to automate.");
        b.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff5a7a3a));
        b.onClick = [this, scene] { arm(scene); };
        b.onContextMenu = [this, param] { plugin_.uiShowParamMenu(param); };
        addAndMakeVisible(b);
    };
    setupLoad(loadA_, "Load A", 0, ParamSceneALoad);
    setupLoad(loadB_, "Load B", 1, ParamSceneBLoad);

    for (juce::Label* l : { &aSlot_, &bSlot_ }) {
        l->setFont(juce::Font(12.0f));
        l->setColour(juce::Label::textColourId, juce::Colour(0xff9fd66b));
        l->setJustificationType(juce::Justification::centredLeft);
        addAndMakeVisible(*l);
    }

    fader_.setSliderStyle(juce::Slider::LinearHorizontal);
    fader_.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    fader_.setRange(0.0, 1.0, 0.001);
    fader_.setColour(juce::Slider::trackColourId, juce::Colour(0xff5a7a3a));
    fader_.setTooltip("Crossfade A <-> B. Right-click to automate.");
    fader_.onValueChange = [this] {
        plugin_.uiSetFader(static_cast<float>(fader_.getValue()));
    };
    fader_.onContextMenu = [this] { plugin_.uiShowParamMenu(ParamABFader); };
    addAndMakeVisible(fader_);
}

void MorphPanel::paint(juce::Graphics& g)
{
    g.setColour(juce::Colour(0xff3a3a3e));
    g.fillRoundedRectangle(getLocalBounds().toFloat(), 6.0f);
}

void MorphPanel::resized()
{
    title_.setBounds(8, 4, getWidth() - 16, 20);
    // Load A/B outer edges line up with the fader track ends (8 .. W-8).
    loadA_.setBounds(8, 28, 74, 22);
    aSlot_.setBounds(86, 28, 40, 22);
    loadB_.setBounds(getWidth() - 82, 28, 74, 22);
    bSlot_.setBounds(getWidth() - 126, 28, 40, 22);
    fader_.setBounds(8, 54, getWidth() - 16, 24);
}

void MorphPanel::arm(int scene)
{
    Command c;
    c.type = CmdType::SetArmScene;
    c.a = (armed_ == scene) ? -1 : scene;
    plugin_.uiCommand(c);
    // Immediate visual feedback; refresh() confirms from the engine mirror.
    loadA_.setToggleState(c.a == 0, juce::dontSendNotification);
    loadB_.setToggleState(c.a == 1, juce::dontSendNotification);
}

void MorphPanel::refresh(const State& s)
{
    armed_ = s.armedScene;
    loadA_.setToggleState(armed_ == 0, juce::dontSendNotification);
    loadB_.setToggleState(armed_ == 1, juce::dontSendNotification);
    aSlot_.setText(s.aSlot >= 0 ? "S" + juce::String(s.aSlot + 1) : "-", juce::dontSendNotification);
    bSlot_.setText(s.bSlot >= 0 ? "S" + juce::String(s.bSlot + 1) : "-", juce::dontSendNotification);
    if (std::abs(fader_.getValue() - s.fader) > 1e-4)
        fader_.setValue(s.fader, juce::dontSendNotification);
}

} // namespace bimbieras