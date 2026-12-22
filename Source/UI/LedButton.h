#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace bimbieras {

// Round-9 activation indicator (E4): a small clickable lamp replacing the old
// "I" text button. It is a Button so the panels keep their onClick wiring; the
// colours come from the LookAndFeel (Theme sets green/grey in E4, E5 re-skins to
// orange + glow). ON = filled lamp, OFF = dark socket.
class LedButton : public juce::Button {
public:
    enum ColourIds {
        OnColourId  = 0x2971b001,
        OffColourId = 0x2971b002,
    };

    explicit LedButton(const juce::String& name = {}) : juce::Button(name) {
        setClickingTogglesState(false);
        setWantsKeyboardFocus(false);
    }

    void setOn(bool on) { setToggleState(on, juce::dontSendNotification); }
    bool isOn() const { return getToggleState(); }

    void paintButton(juce::Graphics& g, bool isMouseOver, bool isMouseDown) override {
        const auto area = getLocalBounds().toFloat().reduced(1.5f);
        const float d = juce::jmin(area.getWidth(), area.getHeight());
        if (d <= 1.0f)
            return;
        const auto centre = area.getCentre();
        const juce::Rectangle<float> lamp(centre.x - d * 0.5f, centre.y - d * 0.5f, d, d);

        const juce::Colour on  = findColour(OnColourId);
        const juce::Colour off = findColour(OffColourId);

        if (isOn()) {
            // Simple lamp: bright fill + rim. E5 adds the outer glow.
            g.setColour(on.withMultipliedAlpha(isMouseDown ? 0.7f : 1.0f));
            g.fillEllipse(lamp.reduced(d * 0.16f));
            g.setColour(isMouseOver ? on.brighter(0.25f) : on);
            g.drawEllipse(lamp, 1.2f);
        } else {
            g.setColour(off);
            g.fillEllipse(lamp.reduced(d * 0.16f));
            g.setColour(off.brighter(0.35f));
            g.drawEllipse(lamp, 1.0f);
        }
    }
};

} // namespace bimbieras
