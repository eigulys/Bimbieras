#include "MorphPanel.h"
#include "UI/Theme.h"

#include <cmath>

namespace bimbieras {

// #4: the auto strip shows a 0-100 scale (signed for Inertia/Spin) while the
// engine keeps physical units. Speed maps exponentially over its 40x range
// (0.05..2 u/s) and Spin magnitude exponentially over 0..360 deg/s, so gentle
// curves get fine control; Inertia maps linearly to -1..1. UI-only mapping -
// serialization and the engine never see the 0-100 numbers.
static double speedToUi(float s)
{
    return 100.0 * std::log(static_cast<double>(s) / 0.05) / std::log(40.0);
}

static float uiToSpeed(double u)
{
    return static_cast<float>(0.05 * std::pow(40.0, u / 100.0));
}

static double spinToUi(float w)
{
    const double m = std::fabs(static_cast<double>(w)) / 360.0;
    const double u = 100.0 * std::log(1.0 + m * (std::exp(3.0) - 1.0)) / 3.0;
    return w < 0.f ? -u : u;
}

static float uiToSpin(double u)
{
    const double m = (std::exp(3.0 * std::fabs(u) / 100.0) - 1.0) / (std::exp(3.0) - 1.0);
    return static_cast<float>(360.0 * m * (u < 0.0 ? -1.0 : 1.0));
}

MorphPanel::MorphPanel(BimbierasPlugin& plugin)
    : plugin_(plugin)
{
    cached_ = makeDefaultState().settings;

    title_.setText("Morph A - B", juce::dontSendNotification);
    title_.setFont(juce::Font(13.0f, juce::Font::bold));
    addAndMakeVisible(title_);

    auto setupLoad = [this](MenuButton& b, const char* text, int scene, int param) {
        b.setButtonText(text);
        b.setTooltip("Arm, then click a snapshot (or play a note) to load it here. Press again to cancel. Right-click to automate.");
        b.setColour(juce::TextButton::buttonOnColourId, palette::accentDim());
        b.onClick = [this, scene] { arm(scene); };
        b.onContextMenu = [this, param] { plugin_.uiShowParamMenu(param); };
        addAndMakeVisible(b);
    };
    setupLoad(loadA_, "Load A", 0, ParamSceneALoad);
    setupLoad(loadB_, "Load B", 1, ParamSceneBLoad);

    for (juce::Label* l : { &aSlot_, &bSlot_ }) {
        l->setFont(juce::Font(12.0f));
        l->setColour(juce::Label::textColourId, palette::accent());
        l->setJustificationType(juce::Justification::centredLeft);
        addAndMakeVisible(*l);
    }

    fader_.setSliderStyle(juce::Slider::LinearHorizontal);
    fader_.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    fader_.setRange(0.0, 1.0, 0.001);
    fader_.setTooltip("Crossfade A <-> B. Right-click to automate.");
    fader_.onValueChange = [this] {
        plugin_.uiSetFader(static_cast<float>(fader_.getValue()));
    };
    fader_.onContextMenu = [this] { plugin_.uiShowParamMenu(ParamABFader); };
    addAndMakeVisible(fader_);

    // Autonomous cursor strip (D9/#4). The lamp is the activator; it keeps
    // running with the editor closed. Boxes show 0-100 (see mapping above);
    // engine clamps: speed 0.05..2 u/s, inertia -1..1, spin -360..360 deg/s.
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
        l->setColour(juce::Label::textColourId, palette::textDim());
        addAndMakeVisible(*l);
    }

    speedBox_.setRange(0.0, 100.0, 1.0);
    speedBox_.setSensitivity(0.5);
    speedBox_.setPrecision(0);
    speedBox_.setTooltip("Cursor speed (0-100, exponential: fine control at low speeds)");

    inertiaBox_.setRange(-100.0, 100.0, 1.0);
    inertiaBox_.setSensitivity(0.5);
    inertiaBox_.setPrecision(0);
    inertiaBox_.setTooltip("Post-bounce speed swing: + gradually slows after each bounce, - speeds up (0 = constant speed)");

    spinBox_.setRange(-100.0, 100.0, 1.0);
    spinBox_.setSensitivity(0.5);
    spinBox_.setPrecision(0);
    spinBox_.setTextSuffix(juce::String());
    spinBox_.setTooltip("Continuous curve of the path: + bends left, - bends right (0 = straight)");

    for (ValueBox* b : { &speedBox_, &inertiaBox_, &spinBox_ }) {
        b->onValueChange = [this] { sendSettings(); };
        addAndMakeVisible(*b);
    }
}

void MorphPanel::paint(juce::Graphics& g)
{
    fillPanel(g, getLocalBounds().toFloat());
}

void MorphPanel::resized()
{
    const int w = getWidth();
    title_.setBounds(8, 4, w - 16, 18);
    // Load A/B outer edges line up with the fader track ends (8 .. W-8).
    loadA_.setBounds(8, 26, 74, 22);
    aSlot_.setBounds(86, 26, 40, 22);
    loadB_.setBounds(w - 82, 26, 74, 22);
    bSlot_.setBounds(w - 126, 26, 40, 22);
    fader_.setBounds(8, 52, w - 16, 20);

    // Auto strip along the bottom: lamp + three label/box pairs spread evenly.
    const int sy = getHeight() - 22;
    autoLed_.setBounds(8, sy + 1, 16, 16);
    autoLabel_.setBounds(28, sy - 1, 36, 18);
    juce::Label* labs[3] = { &speedLabel_, &inertiaLabel_, &spinLabel_ };
    ValueBox* boxes[3] = { &speedBox_, &inertiaBox_, &spinBox_ };
    const int sx = 70;
    const int pairW = juce::jmax(90, (w - 8 - sx) / 3);
    for (int i = 0; i < 3; ++i) {
        const int px = sx + i * pairW;
        labs[i]->setBounds(px, sy - 1, 54, 18);
        boxes[i]->setBounds(px + 56, sy - 1, pairW - 60, 20);
    }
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
    cached_.autoSpeed = uiToSpeed(speedBox_.getValue());
    cached_.autoInertia = static_cast<float>(inertiaBox_.getValue() / 100.0);
    cached_.autoSpin = uiToSpin(spinBox_.getValue());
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
    const double speedUi = speedToUi(cached_.autoSpeed);
    const double inertiaUi = static_cast<double>(cached_.autoInertia) * 100.0;
    const double spinUi = spinToUi(cached_.autoSpin);
    if (!speedBox_.isBusy() && speedBox_.getValue() != speedUi)
        speedBox_.setValue(speedUi);
    if (!inertiaBox_.isBusy() && inertiaBox_.getValue() != inertiaUi)
        inertiaBox_.setValue(inertiaUi);
    if (!spinBox_.isBusy() && spinBox_.getValue() != spinUi)
        spinBox_.setValue(spinUi);
}

} // namespace bimbieras
