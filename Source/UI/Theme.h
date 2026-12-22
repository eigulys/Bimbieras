#pragma once

#include "UI/LedButton.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <cmath>

namespace bimbieras {

// FL Studio style palette (round 9, E5): brushed blue-grey panels, black-ringed
// metallic knobs with a tick ring, orange value arc/pointer, orange accent
// #f58223. Approximate fidelity to User/Naujas GUI ir jopataisymai.png.
namespace palette {

inline juce::Colour window()      { return juce::Colour(0xff23262b); }
inline juce::Colour panelTop()    { return juce::Colour(0xff474d58); }
inline juce::Colour panelBottom() { return juce::Colour(0xff373b44); }
inline juce::Colour panelEdge()   { return juce::Colour(0xff1d2025); }
inline juce::Colour panelBorder() { return juce::Colour(0xff5c636e); }
inline juce::Colour well()        { return juce::Colour(0xff2a2d33); }
inline juce::Colour wellBorder()  { return juce::Colour(0xff565b64); }
inline juce::Colour accent()      { return juce::Colour(0xfff58223); }
inline juce::Colour accentDim()   { return juce::Colour(0xff8a4a15); }
inline juce::Colour text()        { return juce::Colour(0xffdfe2e7); }
inline juce::Colour textDim()     { return juce::Colour(0xff9ba1ab); }
inline juce::Colour ledOff()      { return juce::Colour(0xff55555a); }
inline juce::Colour cellIdle()    { return juce::Colour(0xff3a404a); }
inline juce::Colour ringDark()    { return juce::Colour(0xff15171a); }
inline juce::Colour metalHi()     { return juce::Colour(0xffe8e8e8); }
inline juce::Colour metalMid()    { return juce::Colour(0xffa9aeb6); }
inline juce::Colour metalLo()     { return juce::Colour(0xff6f747c); }

} // namespace palette

// Section chrome shared by every panel: vertical gradient, dark rim, faint
// inner highlight along the top edge.
inline void fillPanel(juce::Graphics& g, juce::Rectangle<float> b)
{
    g.setGradientFill(juce::ColourGradient(palette::panelTop(), 0.f, b.getY(),
                                           palette::panelBottom(), 0.f, b.getBottom(), false));
    g.fillRoundedRectangle(b, 6.f);
    g.setColour(palette::panelEdge());
    g.drawRoundedRectangle(b, 6.f, 1.f);
    g.setColour(palette::panelBorder().withMultipliedAlpha(0.35f));
    g.drawRoundedRectangle(b.reduced(1.0f), 5.f, 1.f);
}

// Inset data field (curve wells, snapshot surface, numeric boxes).
inline void fillWell(juce::Graphics& g, juce::Rectangle<float> b, float radius = 3.f)
{
    g.setColour(palette::well());
    g.fillRoundedRectangle(b, radius);
    g.setColour(palette::panelEdge());
    g.drawRoundedRectangle(b, radius, 1.f);
    g.setColour(palette::wellBorder().withMultipliedAlpha(0.45f));
    g.drawRoundedRectangle(b.reduced(1.0f), juce::jmax(0.f, radius - 1.f), 1.f);
}

// Flat dark theme. Rotary knobs draw a value arc plus a pointer line instead
// of the default thumb bubble, so small offsets stay readable; linear sliders
// get a thin track and a small rectangular thumb; buttons are flat rects.
class Theme : public juce::LookAndFeel_V4 {
public:
    Theme()
    {
        setColour(juce::Slider::rotarySliderFillColourId, palette::accent());
        setColour(juce::Slider::rotarySliderOutlineColourId, juce::Colour(0xff4c525c));
        setColour(juce::Slider::thumbColourId, palette::metalMid());
        setColour(juce::Slider::trackColourId, palette::accent());
        setColour(juce::Slider::textBoxTextColourId, palette::text());
        setColour(juce::Slider::textBoxBackgroundColourId, palette::well());
        setColour(juce::Slider::textBoxHighlightColourId, palette::accent().withMultipliedAlpha(0.4f));
        setColour(juce::Slider::textBoxOutlineColourId, palette::wellBorder());
        setColour(juce::TextButton::buttonColourId, juce::Colour(0xff4b515c));
        setColour(juce::TextButton::buttonOnColourId, palette::accentDim());
        setColour(juce::TextButton::textColourOffId, palette::text());
        setColour(juce::TextButton::textColourOnId, juce::Colour(0xffffd9b3));
        setColour(juce::ComboBox::backgroundColourId, palette::well());
        setColour(juce::ComboBox::textColourId, palette::text());
        setColour(juce::ComboBox::outlineColourId, palette::wellBorder());
        setColour(juce::ComboBox::arrowColourId, palette::accent());
        setColour(juce::ComboBox::focusedOutlineColourId, palette::accent());
        setColour(juce::Label::textColourId, palette::text());
        setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xff3a3f47));
        setColour(juce::PopupMenu::textColourId, palette::text());
        setColour(juce::PopupMenu::highlightedBackgroundColourId, palette::accent());
        setColour(juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        setColour(juce::AlertWindow::backgroundColourId, juce::Colour(0xff3a3f47));
        setColour(juce::AlertWindow::textColourId, palette::text());
        setColour(juce::TextEditor::backgroundColourId, palette::well());
        setColour(juce::TextEditor::textColourId, palette::text());
        setColour(juce::TextEditor::highlightColourId, palette::accent().withMultipliedAlpha(0.35f));
        setColour(juce::TextEditor::outlineColourId, palette::wellBorder());
        setColour(juce::TextEditor::focusedOutlineColourId, palette::accent());
        setColour(juce::ScrollBar::thumbColourId, juce::Colour(0xff5b626e));
        setColour(juce::ScrollBar::trackColourId, palette::well());
        setColour(juce::ResizableWindow::backgroundColourId, juce::Colour(0xff3a3f47));
        // Activation lamps: orange with a glow when on, dark socket when off.
        setColour(LedButton::OnColourId, palette::accent());
        setColour(LedButton::OffColourId, palette::ledOff());
    }

    juce::Font getTextButtonFont(juce::TextButton&, int buttonHeight) override
    {
        // Small square buttons (macro names, "x") get a compact bold face.
        const float size = juce::jmin(13.0f, buttonHeight * 0.65f);
        return buttonHeight <= 18 ? juce::Font(size, juce::Font::bold) : juce::Font(size);
    }

    juce::Font getComboBoxFont(juce::ComboBox&) override { return juce::Font(12.0f); }

    // ---------------------------------------------------------------- knobs --

    // FL-style knob: tick ring, orange value arc, black outer ring, brushed
    // metal body, orange pointer. JUCE measures the rotary angles in screen
    // space (0 = 3 o'clock, clockwise), so cos/sin of the angle is the pointer
    // direction directly - no quarter turn offset.
    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                          juce::Slider& slider) override
    {
        const auto bounds = juce::Rectangle<int>(x, y, width, height).toFloat().reduced(1.f);
        const float r = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.5f;
        if (r < 8.f)
            return;
        const auto c = bounds.getCentre();
        const float sweep = rotaryEndAngle - rotaryStartAngle;
        const float toAngle = rotaryStartAngle + sliderPos * sweep;
        const bool live = slider.isEnabled();
        const juce::Colour arc = live ? slider.findColour(juce::Slider::rotarySliderFillColourId)
                                      : palette::textDim();
        const juce::Colour track = slider.findColour(juce::Slider::rotarySliderOutlineColourId);

        // Tick ring: 11 ticks over the sweep, the passed ones pick up the accent.
        const float tickOut = r - 0.5f;
        const float tickIn = r - 5.0f;
        for (int i = 0; i <= 10; ++i) {
            const float a = rotaryStartAngle + sweep * (static_cast<float>(i) / 10.0f);
            const bool passed = a <= toAngle + 0.001f;
            const float ca = std::cos(a), sa = std::sin(a);
            g.setColour(passed ? arc : track);
            g.drawLine(c.x + ca * tickIn, c.y + sa * tickIn,
                       c.x + ca * tickOut, c.y + sa * tickOut, passed ? 2.0f : 1.4f);
        }

        // Value arc.
        const float arcR = r - 9.0f;
        juce::Path backgroundArc;
        backgroundArc.addCentredArc(c.x, c.y, arcR, arcR, 0.f, rotaryStartAngle, rotaryEndAngle, true);
        g.setColour(track.withMultipliedAlpha(0.65f));
        g.strokePath(backgroundArc, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved,
                                                         juce::PathStrokeType::rounded));
        if (sliderPos > 0.0001f) {
            juce::Path valueArc;
            valueArc.addCentredArc(c.x, c.y, arcR, arcR, 0.f, rotaryStartAngle, toAngle, true);
            g.setColour(arc);
            g.strokePath(valueArc, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved,
                                                        juce::PathStrokeType::rounded));
        }

        // Black outer ring + metallic body.
        const float ringR = r - 11.5f;
        g.setColour(palette::ringDark());
        g.fillEllipse(c.x - ringR, c.y - ringR, ringR * 2.f, ringR * 2.f);

        const float bodyR = ringR - 3.5f;
        juce::ColourGradient metal(palette::metalHi(), c.x - bodyR * 0.45f, c.y - bodyR * 0.55f,
                                   palette::metalLo(), c.x + bodyR * 0.35f, c.y + bodyR * 0.45f, true);
        metal.addColour(0.45, palette::metalMid());
        g.setGradientFill(metal);
        g.fillEllipse(c.x - bodyR, c.y - bodyR, bodyR * 2.f, bodyR * 2.f);
        g.setColour(juce::Colour(0xff1b1e22).withMultipliedAlpha(0.8f));
        g.drawEllipse(c.x - bodyR, c.y - bodyR, bodyR * 2.f, bodyR * 2.f, 1.f);

        // Pointer.
        const float ca = std::cos(toAngle), sa = std::sin(toAngle);
        g.setColour(live ? palette::accent() : palette::textDim());
        g.drawLine(c.x + ca * bodyR * 0.18f, c.y + sa * bodyR * 0.18f,
                   c.x + ca * (bodyR - 2.0f), c.y + sa * (bodyR - 2.0f), 2.4f);
    }

    // -------------------------------------------------------------- sliders --

    void drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float minSliderPos, float maxSliderPos,
                          const juce::Slider::SliderStyle style, juce::Slider& slider) override
    {
        if (style == juce::Slider::LinearHorizontal || style == juce::Slider::LinearBar) {
            drawSliderTrack(g, static_cast<float>(x), static_cast<float>(y),
                            static_cast<float>(width), static_cast<float>(height),
                            sliderPos, true, slider);
            return;
        }
        if (style == juce::Slider::LinearVertical || style == juce::Slider::LinearBarVertical) {
            drawSliderTrack(g, static_cast<float>(x), static_cast<float>(y),
                            static_cast<float>(width), static_cast<float>(height),
                            sliderPos, false, slider);
            return;
        }
        LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, sliderPos,
                                         minSliderPos, maxSliderPos, style, slider);
    }

    // -------------------------------------------------------------- buttons --

    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool shouldDrawButtonAsHighlighted,
                              bool shouldDrawButtonAsDown) override
    {
        juce::ignoreUnused(backgroundColour);
        const auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
        const bool on = button.getToggleState();
        juce::Colour top = on ? palette::accentDim() : juce::Colour(0xff535a66);
        juce::Colour bottom = on ? juce::Colour(0xff6b360c) : juce::Colour(0xff3f4550);
        if (!button.isEnabled()) {
            top = juce::Colour(0xff3a3f47);
            bottom = juce::Colour(0xff33373d);
        } else if (shouldDrawButtonAsDown) {
            top = top.darker(0.25f);
            bottom = bottom.darker(0.25f);
        } else if (shouldDrawButtonAsHighlighted) {
            top = top.brighter(0.12f);
            bottom = bottom.brighter(0.12f);
        }
        g.setGradientFill(juce::ColourGradient(top, 0.f, bounds.getY(), bottom, 0.f, bounds.getBottom(), false));
        g.fillRoundedRectangle(bounds, 4.f);
        g.setColour(on ? palette::accent().withMultipliedAlpha(0.75f) : palette::panelBorder().withMultipliedAlpha(0.6f));
        g.drawRoundedRectangle(bounds, 4.f, 1.f);
    }

    // ------------------------------------------------------------- combos ----

    void drawComboBox(juce::Graphics& g, int width, int height, bool isButtonDown,
                      int buttonX, int buttonY, int buttonW, int buttonH,
                      juce::ComboBox& box) override
    {
        const auto bounds = juce::Rectangle<int>(0, 0, width, height).toFloat().reduced(0.5f);
        fillWell(g, bounds, 3.f);
        if (isButtonDown) {
            g.setColour(palette::accent().withMultipliedAlpha(0.18f));
            g.fillRoundedRectangle(bounds, 3.f);
        }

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

    // ------------------------------------------------------------ tick boxes --

    void drawTickBox(juce::Graphics& g, juce::Component&, float x, float y, float w, float h,
                     bool ticked, bool isEnabled, bool shouldDrawButtonAsHighlighted,
                     bool shouldDrawButtonAsDown) override
    {
        juce::ignoreUnused(shouldDrawButtonAsHighlighted, shouldDrawButtonAsDown);
        const juce::Rectangle<float> box(x, y, w, h);
        g.setColour(isEnabled ? palette::well() : juce::Colour(0xff3a3f47));
        g.fillRoundedRectangle(box, 3.f);
        g.setColour(isEnabled ? palette::wellBorder() : juce::Colour(0xff4a4f57));
        g.drawRoundedRectangle(box, 3.f, 1.f);
        if (ticked) {
            g.setColour(palette::accent());
            juce::Path check;
            check.startNewSubPath(box.getX() + box.getWidth() * 0.20f, box.getCentreY());
            check.lineTo(box.getX() + box.getWidth() * 0.42f, box.getBottom() - box.getHeight() * 0.22f);
            check.lineTo(box.getX() + box.getWidth() * 0.82f, box.getY() + box.getHeight() * 0.22f);
            g.strokePath(check, juce::PathStrokeType(1.8f, juce::PathStrokeType::curved,
                                                     juce::PathStrokeType::rounded));
        }
    }

private:
    // FL-style groove: dark inset channel, orange fill up to the thumb, brushed
    // metal thumb with two grip lines.
    void drawSliderTrack(juce::Graphics& g, float x, float y, float w, float h,
                         float sliderPos, bool horizontal, juce::Slider& slider)
    {
        const float thick = 5.f;

        const juce::Rectangle<float> groove = horizontal
            ? juce::Rectangle<float>(x, y + h * 0.5f - thick * 0.5f, w, thick)
            : juce::Rectangle<float>(x + w * 0.5f - thick * 0.5f, y, thick, h);

        g.setColour(palette::well());
        g.fillRoundedRectangle(groove, thick * 0.5f);
        g.setColour(palette::panelEdge().withMultipliedAlpha(0.8f));
        g.drawRoundedRectangle(groove, thick * 0.5f, 1.f);

        const juce::Colour fill = slider.isEnabled()
            ? slider.findColour(juce::Slider::trackColourId)
            : palette::textDim();
        const juce::Rectangle<float> filled = horizontal
            ? groove.withWidth(juce::jmax(0.f, sliderPos - groove.getX()))
            : groove.withHeight(juce::jmax(0.f, groove.getBottom() - sliderPos));
        g.setColour(fill);
        g.fillRoundedRectangle(filled, thick * 0.5f);

        // Thumb.
        const float tLong = juce::jmin(h - 2.f, 20.f);
        const float tShort = 12.f;
        const juce::Rectangle<float> thumb = horizontal
            ? juce::Rectangle<float>(sliderPos - tShort * 0.5f, y + h * 0.5f - tLong * 0.5f, tShort, tLong)
            : juce::Rectangle<float>(x + w * 0.5f - tLong * 0.5f, sliderPos - tShort * 0.5f, tLong, tShort);
        if (thumb.getWidth() > 2.f && thumb.getHeight() > 2.f) {
            // Brushed metal: light on the leading edge, dark on the trailing one.
            const juce::ColourGradient metal(
                palette::metalHi(),
                horizontal ? thumb.getX() : thumb.getCentreX(),
                horizontal ? thumb.getCentreY() : thumb.getY(),
                palette::metalLo(),
                horizontal ? thumb.getRight() : thumb.getRight(),
                horizontal ? thumb.getCentreY() : thumb.getBottom(), false);
            g.setGradientFill(metal);
            g.fillRoundedRectangle(thumb, 3.f);
            g.setColour(juce::Colour(0xff1b1e22));
            g.drawRoundedRectangle(thumb, 3.f, 1.f);
            // Grip groove across the thumb, perpendicular to travel.
            g.setColour(juce::Colour(0xff5c6169));
            if (horizontal)
                g.drawLine(thumb.getX() + 2.5f, thumb.getCentreY(),
                           thumb.getRight() - 2.5f, thumb.getCentreY(), 1.f);
            else
                g.drawLine(thumb.getCentreX(), thumb.getY() + 2.5f,
                           thumb.getCentreX(), thumb.getBottom() - 2.5f, 1.f);
        }
    }
};

} // namespace bimbieras
