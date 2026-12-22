#pragma once

#include "Bridge/BimbierasPlugin.h"
#include "UI/ValueBox.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace bimbieras {

// Note trigger settings (2b, R2-Q7/R5-Q2, round-9 E4): base note, velocity->
// morph-time toggle, fixed morph time, min/max times. The three time values are
// ValueBoxes (drag / double-click to type) instead of sliders, so the panel fits
// the narrow left column under the assignments. "Last" shows the last received
// note + velocity so the Pitch->note mapping can be verified in FL.
class NotesPanel : public juce::Component {
public:
    explicit NotesPanel(BimbierasPlugin& plugin);
    void paint(juce::Graphics& g) override;
    void resized() override;
    void refresh(const State& s, int lastNote, int lastVel);

    static juce::String noteName(int n);

private:
    void sendSettings();

    BimbierasPlugin& plugin_;
    Settings cached_;

    juce::Label title_;
    juce::Label baseLabel_;
    juce::ComboBox baseNote_;
    juce::ToggleButton velMode_;
    juce::Label timeLabel_;
    ValueBox timeBox_;
    juce::Label lastLabel_;
    juce::Label minLabel_;
    ValueBox minBox_;
    juce::Label maxLabel_;
    ValueBox maxBox_;
};

} // namespace bimbieras
