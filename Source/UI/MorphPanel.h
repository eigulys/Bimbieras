#pragma once

#include "Bridge/BimbierasPlugin.h"
#include "UI/MenuSlider.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace bimbieras {

// A/B scenes (2a): "Load A" / "Load B" arm buttons replace the slow dropdowns.
// Press one, then pick a snapshot (click in the morph field or a MIDI note) to
// load it into that scene; the button disarms itself. Press again to cancel.
// The fader crossfades A<->B (R2-Q6 load rule lives in the engine).
class MorphPanel : public juce::Component {
public:
    explicit MorphPanel(BimbierasPlugin& plugin);
    void paint(juce::Graphics& g) override;
    void resized() override;
    void refresh(const State& s);

private:
    void arm(int scene);   // 0 = A, 1 = B; toggles the armed state

    BimbierasPlugin& plugin_;
    int armed_ = -1;

    juce::Label title_;
    MenuButton loadA_;
    MenuButton loadB_;
    juce::Label aSlot_;
    juce::Label bSlot_;
    MenuSlider fader_;
};

} // namespace bimbieras