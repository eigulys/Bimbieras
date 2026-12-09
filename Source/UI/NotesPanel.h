#pragma once

#include "Bridge/BimbierasPlugin.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace bimbieras {

// Note trigger settings (2b, R2-Q7/R5-Q2): base note, velocity->morph-time
// toggle, fixed morph time, min/max times. "Last" shows the last received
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
    juce::Slider morphTime_;
    juce::Label lastLabel_;
    juce::Label minLabel_;
    juce::Slider minTime_;
    juce::Label maxLabel_;
    juce::Slider maxTime_;
};

} // namespace bimbieras
