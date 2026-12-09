#pragma once

#include "Bridge/BimbierasPlugin.h"
#include "UI/MenuSlider.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace bimbieras {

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
    void confirmRemove(int i);

    BimbierasPlugin& plugin_;
    std::function<void(int)> onSelect_;
    int selected_ = 0;
    uint32_t lastMask_ = 0;

    MenuSlider knobs_[kMaxMacros];
    juce::TextButton labels_[kMaxMacros];
    juce::TextButton remove_[kMaxMacros];
    juce::TextButton add_;
};

} // namespace bimbieras