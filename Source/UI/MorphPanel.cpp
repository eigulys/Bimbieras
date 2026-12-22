#include "MorphPanel.h"

namespace bimbieras {

MorphPanel::MorphPanel(BimbierasPlugin& plugin)
    : plugin_(plugin)
{
    cached_ = makeDefaultState().settings;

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

    // Autonomous cursor strip (D9). The lamp is the activator; it keeps running
    // with the editor closed. Engine clamps: speed 0.05..2, inertia 0..1, spin -180..180.
    autoLed_.setTooltip("Autonomous X/Y morph cursor: on = the cursor drifts and bounces around the field");
    autoLed_.onClick = [this] {
        cached_.autoMorphOn = !cached_.autoMorphOn;
        autoLed_.setOn(cached_.autoMorphOn);
        sendSettings();
    };
    addAndMakeVisible(autoLed_);

    autoLabel_.setText("Auto", juce::dontSendNotification);
    speedLabel_.setText("Speed", juce::dontSendNotification);
    inertiaLabel_.setText("Inertia", juce::dontSendNotification);
    spinLabel_.setText("Spin", juce::dontSendNotification);
    for (juce::Label* l : { &autoLabel_, &speedLabel_, &inertiaLabel_, &spinLabel_ }) {
        l->setFont(juce::Font(11.0f));
        l->setColour(juce::Label::textColourId, juce::Colours::lightgrey);
        addAndMakeVisible(*l);
    }

    speedBox_.setRange(0.05, 2.0, 0.01);
    speedBox_.setSensitivity(0.01);
    speedBox_.setPrecision(2);
    speedBox_.setTooltip("Cursor speed in field units per second");

    inertiaBox_.setRange(0.0, 1.0, 0.01);
    inertiaBox_.setSensitivity(0.01);
    inertiaBox_.setPrecision(2);
    inertiaBox_.setTooltip("Heading smoothing on bounce (0 = hard bounce, 1 = wide arc)");

    spinBox_.setRange(-180.0, 180.0, 1.0);
    spinBox_.setSensitivity(2.0);
    spinBox_.setPrecision(0);
    spinBox_.setTextSuffix(juce::String());
    spinBox_.setTooltip("Degrees added to the heading on every wall bounce");

    for (ValueBox* b : { &speedBox_, &inertiaBox_, &spinBox_ }) {
        b->onValueChange = [this] { sendSettings(); };
        addAndMakeVisible(*b);
    }
}

void MorphPanel::paint(juce::Graphics& g)
{
    g.setColour(juce::Colour(0xff3a3a3e));
    g.fillRoundedRectangle(getLocalBounds().toFloat(), 6.0f);
}

void MorphPanel::resized()
{
    const int w = getWidth();
    title_.setBounds(8, 4, w - 16, 18);
    // Load A/B outer edges line up with the fader track ends (8 .. W-8).
    loadA_.setBounds(8, 24, 74, 22);
    aSlot_.setBounds(86, 24, 40, 22);
    loadB_.setBounds(w - 82, 24, 74, 22);
    bSlot_.setBounds(w - 126, 24, 40, 22);
    fader_.setBounds(8, 50, w - 16, 20);

    // Auto strip along the bottom.
    const int sy = 74;
    autoLed_.setBounds(8, sy, 14, 14);
    autoLabel_.setBounds(26, sy - 2, 34, 18);
    speedLabel_.setBounds(66, sy - 2, 40, 18);
    speedBox_.setBounds(108, sy - 2, 60, 18);
    inertiaLabel_.setBounds(176, sy - 2, 44, 18);
    inertiaBox_.setBounds(222, sy - 2, 58, 18);
    spinLabel_.setBounds(288, sy - 2, 28, 18);
    spinBox_.setBounds(318, sy - 2, 58, 18);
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

void MorphPanel::sendSettings()
{
    cached_.autoSpeed = static_cast<float>(speedBox_.getValue());
    cached_.autoInertia = static_cast<float>(inertiaBox_.getValue());
    cached_.autoSpin = static_cast<float>(spinBox_.getValue());
    plugin_.uiSetSettings(cached_);
}

void MorphPanel::refresh(const State& s)
{
    armed_ = s.armedScene;
    cached_ = s.settings;
    loadA_.setToggleState(armed_ == 0, juce::dontSendNotification);
    loadB_.setToggleState(armed_ == 1, juce::dontSendNotification);
    aSlot_.setText(s.aSlot >= 0 ? "S" + juce::String(s.aSlot + 1) : "-", juce::dontSendNotification);
    bSlot_.setText(s.bSlot >= 0 ? "S" + juce::String(s.bSlot + 1) : "-", juce::dontSendNotification);
    if (std::abs(fader_.getValue() - s.fader) > 1e-4)
        fader_.setValue(s.fader, juce::dontSendNotification);

    autoLed_.setOn(cached_.autoMorphOn);
    if (!speedBox_.isBusy() && speedBox_.getValue() != cached_.autoSpeed)
        speedBox_.setValue(cached_.autoSpeed);
    if (!inertiaBox_.isBusy() && inertiaBox_.getValue() != cached_.autoInertia)
        inertiaBox_.setValue(cached_.autoInertia);
    if (!spinBox_.isBusy() && spinBox_.getValue() != cached_.autoSpin)
        spinBox_.setValue(cached_.autoSpin);
}

} // namespace bimbieras
