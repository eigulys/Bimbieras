#pragma once

#include "Bridge/BimbierasPlugin.h"
#include "UI/LedButton.h"
#include "UI/MenuSlider.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace bimbieras {

// All 10 macro slots are always visible (D2). The corner LED activates or
// deactivates a macro; deactivating keeps its assignments and FL links and only
// stops the output, and the knob stays draggable so a position can be edited
// silently. No "+"/"x" any more.
class MacroPanel : public juce::Component, private juce::Slider::Listener {
public:
    MacroPanel(BimbierasPlugin& plugin, std::function<void(int)> onSelect);
    void paint(juce::Graphics& g) override;
    void resized() override;
    void refresh(const State& s);
    void setSelected(int m);

private:
    void sliderValueChanged(juce::Slider* s) override;
    void sliderDragStarted(juce::Slider* s) override;
    void toggleMacro(int i);

    BimbierasPlugin& plugin_;
    std::function<void(int)> onSelect_;
    int selected_ = 0;
    uint32_t lastMask_ = 0;

    MenuSlider knobs_[kMaxMacros];
    juce::TextButton labels_[kMaxMacros];
    LedButton leds_[kMaxMacros];   // activation lamp
};

} // namespace bimbieras
