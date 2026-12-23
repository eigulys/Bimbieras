#pragma once

#include "Bridge/BimbierasPlugin.h"
#include "UI/LedButton.h"
#include "UI/MenuSlider.h"
#include "UI/ValueBox.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace bimbieras {

// A/B scenes (2a): "Load A" / "Load B" arm buttons replace the slow dropdowns.
// Press one, then pick a snapshot (click in the morph field or a MIDI note) to
// load it into that scene; the button disarms itself. Press again to cancel.
// The fader crossfades A<->B (R2-Q6 load rule lives in the engine).
// Bottom strip (E4, D9/#4): the autonomous X/Y cursor - an "Auto" lamp plus
// Speed / Inertia / Spin ValueBoxes on a 0-100 scale (mapped to the engine's
// physical units). The lamp stays live even with the editor closed; the engine
// owns the physics.
class MorphPanel : public juce::Component {
public:
    explicit MorphPanel(BimbierasPlugin& plugin);
    void paint(juce::Graphics& g) override;
    void resized() override;
    void refresh(const State& s);

private:
    void arm(int scene);   // 0 = A, 1 = B; toggles the armed state
    void sendSettings();

    BimbierasPlugin& plugin_;
    int armed_ = -1;
    Settings cached_;

    juce::Label title_;
    MenuButton loadA_;
    MenuButton loadB_;
    juce::Label aSlot_;
    juce::Label bSlot_;
    MenuSlider fader_;

    LedButton autoLed_;
    juce::Label autoLabel_;
    juce::Label speedLabel_;
    ValueBox speedBox_;
    juce::Label inertiaLabel_;
    ValueBox inertiaBox_;
    juce::Label spinLabel_;
    ValueBox spinBox_;
};

} // namespace bimbieras
