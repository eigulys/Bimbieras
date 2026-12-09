#pragma once

#include "Bridge/BimbierasPlugin.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace bimbieras {

// Assignment-point count spinbox for the top bar: an editable number plus
// up/down arrows. Points activate sequentially (A1..N); the FL-side internal
// controllers carry the same A1..A60 names.
class OutPanel : public juce::Component {
public:
    explicit OutPanel(BimbierasPlugin& plugin);
    void paint(juce::Graphics& g) override;
    void resized() override;
    void refresh(const State& s);

private:
    BimbierasPlugin& plugin_;
    bool updating_ = false;

    juce::Label label_;
    juce::Slider count_;
    juce::Label info_;
};

} // namespace bimbieras