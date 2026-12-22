#pragma once

#include "UI/LedButton.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <cmath>

namespace bimbieras {

// Flat dark theme. Rotary knobs draw a value arc plus a pointer line instead
// of the default thumb bubble, so small offsets stay readable; linear sliders
// get a thin track and a small rectangular thumb; buttons are flat rects.
class Theme : public juce::LookAndFeel_V4 {
public:
    Theme()
    {
        setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xff9fd66b));
        setColour(juce::Slider::rotarySliderOutlineColourId, juce::Colour(0xff4a4a50));
        setColour(juce::Slider::thumbColourId, juce::Colour(0xffd0d0d0));
        setColour(juce::Slider::trackColourId, juce::Colour(0xff5a7a3a));
        setColour(juce::Slider::textBoxTextColourId, juce::Colours::lightgrey);
        setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xff26262a));
        setColour(juce::Slider::textBoxOutlineColourId, juce::Colour(0xff55555a));
        setColour(juce::TextButton::textColourOffId, juce::Colours::lightgrey);
        setColour(juce::TextButton::textColourOnId, juce::Colour(0xffd6f0b0));
        setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff26262a));
        setColour(juce::ComboBox::textColourId, juce::Colours::lightgrey);
        setColour(juce::ComboBox::outlineColourId, juce::Colour(0xff55555a));
        setColour(juce::ComboBox::arrowColourId, juce::Colour(0xff909098));
        setColour(juce::ComboBox::focusedOutlineColourId, juce::Colour(0xff9fd66b));
        setColour(juce::Label::textColourId, juce::Colours::lightgrey);
        setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xff3a3a3e));
        setColour(juce::PopupMenu::textColourId, juce::Colours::lightgrey);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, juce::Colour(0xff5a7a3a));
        setColour(juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        setColour(juce::AlertWindow::backgroundColourId, juce::Colour(0xff3a3a3e));
        setColour(juce::AlertWindow::textColourId, juce::Colours::lightgrey);
        setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xff26262a));
        setColour(juce::TextEditor::textColourId, juce::Colours::lightgrey);
        setColour(juce::TextEditor::outlineColourId, juce::Colour(0xff55555a));
        setColour(juce::TextEditor::focusedOutlineColourId, juce::Colour(0xff9fd66b));
        setColour(juce::ScrollBar::thumbColourId, juce::Colour(0xff55555a));
        setColour(juce::ScrollBar::trackColourId, juce::Colour(0xff2d2d30));
        // Activation lamps (E4). Round-9 theme pass re-skins these to orange + glow.
        setColour(LedButton::OnColourId, juce::Colour(0xff9fd66b));
        setColour(LedButton::OffColourId, juce::Colour(0xff55555a));
    }

    juce::Font getTextButtonFont(juce::TextButton&, int buttonHeight) override
    {
        // Small square buttons (macro names, "x") get a compact bold face.
        const float size = juce::jmin(13.0f, buttonHeight * 0.65f);
        return buttonHeight <= 18 ? juce::Font(size, juce::Font::bold) : juce::Font(size);
    }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                          juce::Slider& slider) override
    {
        const auto bounds = juce::Rectangle<int>(x, y, width, height).toFloat().reduced(2.f);
        const float radius = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.5f;
        if (radius <= 2.f)
            return;
        const auto centre = bounds.getCentre();
        const float toAngle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
        const float arcRadius = radius - 3.f;

        juce::Path backgroundArc;
        backgroundArc.addCentredArc(centre.x, centre.y, arcRadius, arcRadius, 0.f,
                                    rotaryStartAngle, rotaryEndAngle, true);
        g.setColour(slider.findColour(juce::Slider::rotarySliderOutlineColourId));
        g.strokePath(backgroundArc, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved,
                                                         juce::PathStrokeType::rounded));

        if (sliderPos > 0.0001f) {
            juce::Path valueArc;
            valueArc.addCentredArc(centre.x, centre.y, arcRadius, arcRadius, 0.f,
                                   rotaryStartAngle, toAngle, true);
            g.setColour(slider.findColour(juce::Slider::rotarySliderFillColourId));
            g.strokePath(valueArc, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved,
                                                        juce::PathStrokeType::rounded));
        }

        g.setColour(juce::Colour(0xff26262a));
        g.fillEllipse(centre.x - radius + 5.f, centre.y - radius + 5.f,
                      (radius - 5.f) * 2.f, (radius - 5.f) * 2.f);

        const float ca = std::cos(toAngle - juce::MathConstants<float>::halfPi);
        const float sa = std::sin(toAngle - juce::MathConstants<float>::halfPi);
        g.setColour(slider.isEnabled() ? juce::Colour(0xffe0e0e0) : juce::Colour(0xff707078));
        g.drawLine(centre.x + ca * radius * 0.25f, centre.y + sa * radius * 0.25f,
                   centre.x + ca * (radius - 1.f), centre.y + sa * (radius - 1.f), 2.0f);
    }

    void drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float minSliderPos, float maxSliderPos,
                          const juce::Slider::SliderStyle style, juce::Slider& slider) override
    {
        if (style == juce::Slider::LinearHorizontal || style == juce::Slider::LinearBar) {
            const float trackY = y + height * 0.5f - 1.5f;
            g.setColour(juce::Colour(0xff4a4a50));
            g.fillRoundedRectangle(static_cast<float>(x), trackY, static_cast<float>(width), 3.f, 1.5f);
            g.setColour(slider.findColour(juce::Slider::trackColourId));
            g.fillRoundedRectangle(static_cast<float>(x), trackY,
                                   juce::jmax(0.f, sliderPos - x), 3.f, 1.5f);
            g.setColour(slider.findColour(juce::Slider::thumbColourId));
            g.fillRoundedRectangle(sliderPos - 3.f, y + height * 0.5f - 7.f, 6.f, 14.f, 2.f);
            return;
        }
        if (style == juce::Slider::LinearVertical || style == juce::Slider::LinearBarVertical) {
            const float trackX = x + width * 0.5f - 1.5f;
            g.setColour(juce::Colour(0xff4a4a50));
            g.fillRoundedRectangle(trackX, static_cast<float>(y), 3.f, static_cast<float>(height), 1.5f);
            g.setColour(slider.findColour(juce::Slider::trackColourId));
            g.fillRoundedRectangle(trackX, sliderPos, 3.f, juce::jmax(0.f, y + height - sliderPos), 1.5f);
            g.setColour(slider.findColour(juce::Slider::thumbColourId));
            g.fillRoundedRectangle(x + width * 0.5f - 7.f, sliderPos - 3.f, 14.f, 6.f, 2.f);
            return;
        }
        LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, sliderPos,
                                         minSliderPos, maxSliderPos, style, slider);
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool shouldDrawButtonAsHighlighted,
                              bool shouldDrawButtonAsDown) override
    {
        const auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
        juce::Colour fill(0xff4a4a50);
        if (button.getToggleState())
            fill = juce::Colour(0xff5a7a3a);
        if (shouldDrawButtonAsDown)
            fill = fill.brighter(0.15f);
        else if (shouldDrawButtonAsHighlighted)
            fill = fill.brighter(0.08f);
        if (!button.isEnabled())
            fill = juce::Colour(0xff3a3a3e);
        g.setColour(fill);
        g.fillRoundedRectangle(bounds, 4.f);
        g.setColour(juce::Colour(0xff5a5a62));
        g.drawRoundedRectangle(bounds, 4.f, 1.f);
    }

    void drawComboBox(juce::Graphics& g, int width, int height, bool isButtonDown,
                      int buttonX, int buttonY, int buttonW, int buttonH,
                      juce::ComboBox& box) override
    {
        const auto bounds = juce::Rectangle<int>(0, 0, width, height).toFloat().reduced(0.5f);
        g.setColour(box.findColour(juce::ComboBox::backgroundColourId));
        g.fillRoundedRectangle(bounds, 3.f);
        g.setColour(box.findColour(juce::ComboBox::outlineColourId));
        g.drawRoundedRectangle(bounds, 3.f, 1.f);

        const auto arrowZone = juce::Rectangle<int>(buttonX, buttonY, buttonW, buttonH).toFloat();
        juce::Path p;
        p.addTriangle(arrowZone.getX() + arrowZone.getWidth() * 0.3f,
                      arrowZone.getY() + arrowZone.getHeight() * 0.35f,
                      arrowZone.getX() + arrowZone.getWidth() * 0.7f,
                      arrowZone.getY() + arrowZone.getHeight() * 0.35f,
                      arrowZone.getX() + arrowZone.getWidth() * 0.5f,
                      arrowZone.getY() + arrowZone.getHeight() * 0.7f);
        g.setColour(box.findColour(juce::ComboBox::arrowColourId));
        g.fillPath(p);
    }

    void positionComboBoxText(juce::ComboBox& box, juce::Label& label) override
    {
        // Narrow point selectors: keep the text area wide enough for "A60".
        label.setBounds(3, 0, box.getWidth() - 16, box.getHeight());
        label.setFont(juce::Font(12.0f));
    }

    void drawTickBox(juce::Graphics& g, juce::Component&, float x, float y, float w, float h,
                     bool ticked, bool isEnabled, bool shouldDrawButtonAsHighlighted,
                     bool shouldDrawButtonAsDown) override
    {
        const juce::Rectangle<float> box(x, y, w, h);
        g.setColour(isEnabled ? juce::Colour(0xff26262a) : juce::Colour(0xff3a3a3e));
        g.fillRoundedRectangle(box, 3.f);
        g.setColour(juce::Colour(0xff5a5a62));
        g.drawRoundedRectangle(box, 3.f, 1.f);
        if (ticked) {
            g.setColour(juce::Colour(0xff9fd66b));
            g.fillRoundedRectangle(box.reduced(3.f), 2.f);
        }
    }
};

} // namespace bimbieras
