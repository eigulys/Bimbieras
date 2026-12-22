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
        const auto area = getLocalBounds().toFloat();
        const float d = juce::jmin(area.getWidth(), area.getHeight());
        if (d <= 1.0f)
            return;
        const auto centre = area.getCentre();
        const juce::Rectangle<float> lamp(centre.x - d * 0.5f, centre.y - d * 0.5f, d, d);

        const juce::Colour on  = findColour(OnColourId);
        const juce::Colour off = findColour(OffColourId);
        // The lamp core is smaller than the widget so the glow has room to fade.
        const float core = d * 0.55f;

        if (isOn()) {
            const juce::Colour lit = on.withMultipliedLightness(isMouseDown ? 0.75f : 1.0f);
            // Outer glow (E5): radial fade from the core out to the widget edge.
            g.setGradientFill(juce::ColourGradient(lit.withMultipliedAlpha(isMouseOver ? 0.75f : 0.55f),
                                                   centre.x, centre.y,
                                                   lit.withAlpha(0.0f),
                                                   centre.x + d * 0.5f, centre.y, true));
            g.fillEllipse(lamp);
            // Hot core + rim.
            g.setGradientFill(juce::ColourGradient(lit.brighter(0.6f),
                                                   centre.x - core * 0.2f, centre.y - core * 0.2f,
                                                   lit,
                                                   centre.x + core * 0.5f, centre.y + core * 0.5f, true));
            g.fillEllipse(centre.x - core * 0.5f, centre.y - core * 0.5f, core, core);
            g.setColour(lit.brighter(0.3f));
            g.drawEllipse(centre.x - core * 0.5f, centre.y - core * 0.5f, core, core, 1.0f);
        } else {
            g.setColour(off.withMultipliedAlpha(0.35f));
            g.fillEllipse(centre.x - core * 0.5f, centre.y - core * 0.5f, core, core);
            g.setColour(off);
            g.drawEllipse(centre.x - core * 0.5f, centre.y - core * 0.5f, core, core, 1.2f);
        }
    }
};

} // namespace bimbieras
