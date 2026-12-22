#include "ValueBox.h"

#include <cmath>
#include <cstdlib>

namespace bimbieras {

ValueBox::ValueBox()
{
    editor_.setFont(juce::Font(12.0f));
    editor_.setMultiLine(false);
    editor_.setReturnKeyStartsNewLine(false);
    editor_.setCaretVisible(true);
    editor_.addListener(this);
    editor_.setVisible(false);
    addChildComponent(editor_);

    setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
}

void ValueBox::setRange(double lo, double hi, double step)
{
    lo_ = lo;
    hi_ = hi;
    step_ = step;
    value_ = clampValue(value_);
    repaint();
}

void ValueBox::setSensitivity(double unitsPerPixel)
{
    sensitivity_ = unitsPerPixel > 0.0 ? unitsPerPixel : 1.0;
}

void ValueBox::setPrecision(int decimals)
{
    decimals_ = juce::jmax(0, decimals);
    repaint();
}

void ValueBox::setTextSuffix(const juce::String& suffix)
{
    suffix_ = suffix;
    repaint();
}

double ValueBox::clampValue(double v) const
{
    if (step_ > 0.0)
        v = std::round((v - lo_) / step_) * step_ + lo_;
    if (v < lo_) v = lo_;
    if (v > hi_) v = hi_;
    return v;
}

juce::String ValueBox::displayText() const
{
    return juce::String(value_, decimals_) + suffix_;
}

void ValueBox::setValue(double v, bool notify)
{
    const double nv = clampValue(v);
    const bool changed = nv != value_;
    if (!changed && !editing_)
        return;   // float/double churn guard: nothing visible to update
    value_ = nv;
    if (!editing_)
        repaint();
    if (notify && changed && onValueChange)
        onValueChange();
}

void ValueBox::enablementChanged()
{
    juce::Component::enablementChanged();
    if (!isEnabled() && editing_)
        hideEditor();
    repaint();
}

void ValueBox::paint(juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(juce::Colour(0xff26262a));
    g.fillRoundedRectangle(b, 3.f);
    g.setColour(juce::Colour(0xff55555a));
    g.drawRoundedRectangle(b, 3.f, 1.f);

    if (!editing_) {
        g.setColour(isEnabled() ? juce::Colours::lightgrey : juce::Colour(0xff6a6a72));
        g.setFont(juce::Font(12.0f));
        g.drawText(displayText(), b.reduced(5.f, 0.f).toNearestInt(),
                   juce::Justification::centredRight);
    }
}

void ValueBox::resized()
{
    editor_.setBounds(getLocalBounds());
}

void ValueBox::mouseDown(const juce::MouseEvent& e)
{
    if (!isEnabled())
        return;
    dragging_ = false;
    lastDragY_ = e.y;
}

void ValueBox::mouseDrag(const juce::MouseEvent& e)
{
    if (!isEnabled())
        return;
    dragging_ = true;
    const int dy = e.y - lastDragY_;
    lastDragY_ = e.y;
    // Dragging up (negative dy) increases the value. Shift gives a fine step.
    const double sens = sensitivity_ * (e.mods.isShiftDown() ? 0.1 : 1.0);
    setValue(value_ - static_cast<double>(dy) * sens, true);
}

void ValueBox::mouseUp(const juce::MouseEvent&)
{
    dragging_ = false;
}

void ValueBox::mouseDoubleClick(const juce::MouseEvent&)
{
    if (!isEnabled() || editing_)
        return;
    editing_ = true;
    editor_.setText(juce::String(value_, decimals_), juce::dontSendNotification);
    editor_.setVisible(true);
    editor_.grabKeyboardFocus();
    editor_.selectAll();
    repaint();
}

void ValueBox::textEditorReturnKeyPressed(juce::TextEditor&)
{
    commitText();
}

void ValueBox::textEditorEscapeKeyPressed(juce::TextEditor&)
{
    hideEditor();   // cancel: keep the previous value
}

void ValueBox::textEditorFocusLost(juce::TextEditor&)
{
    commitText();
}

void ValueBox::commitText()
{
    if (!editing_)
        return;
    const juce::String t = editor_.getText().trim();
    const char* raw = t.toRawUTF8();
    char* end = nullptr;
    const double v = std::strtod(raw, &end);
    if (t.isNotEmpty() && end != raw && *end == '\0')
        setValue(clampValue(v), true);
    hideEditor();
}

void ValueBox::hideEditor()
{
    editing_ = false;
    editor_.setVisible(false);
    repaint();
}

} // namespace bimbieras
