#include "NotesPanel.h"

namespace bimbieras {

juce::String NotesPanel::noteName(int n)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    if (n < 0 || n > 127)
        return "?";
    // FL convention: C5 = MIDI 60.
    return juce::String(names[n % 12]) + juce::String(n / 12);
}

NotesPanel::NotesPanel(BimbierasPlugin& plugin)
    : plugin_(plugin)
{
    title_.setText("Note trigger", juce::dontSendNotification);
    title_.setFont(juce::Font(13.0f, juce::Font::bold));
    title_.setColour(juce::Label::textColourId, juce::Colours::lightgrey);
    addAndMakeVisible(title_);

    baseLabel_.setText("Base", juce::dontSendNotification);
    baseLabel_.setFont(juce::Font(11.0f));
    baseLabel_.setColour(juce::Label::textColourId, juce::Colours::lightgrey);
    addAndMakeVisible(baseLabel_);

    for (int n = 0; n <= 127; ++n)
        baseNote_.addItem(noteName(n) + " (" + juce::String(n) + ")", n + 1);
    baseNote_.setTooltip("Snapshot S1 triggers at this note; S2 at +1 semitone, etc.");
    baseNote_.onChange = [this] { sendSettings(); };
    addAndMakeVisible(baseNote_);

    velMode_.setButtonText("Velocity -> time");
    velMode_.setTooltip("ON: low velocity = longer morph (Min..Max time)");
    velMode_.onClick = [this] { sendSettings(); };
    addAndMakeVisible(velMode_);

    timeLabel_.setText("Time", juce::dontSendNotification);
    timeLabel_.setFont(juce::Font(11.0f));
    timeLabel_.setColour(juce::Label::textColourId, juce::Colours::lightgrey);
    addAndMakeVisible(timeLabel_);

    auto setupTime = [this](juce::Slider& s, double max, const char* tip) {
        s.setSliderStyle(juce::Slider::LinearHorizontal);
        s.setTextBoxStyle(juce::Slider::TextBoxRight, false, 38, 18);
        s.setRange(1.0, max, 1.0);
        s.setTooltip(tip);
        s.setColour(juce::Slider::trackColourId, juce::Colour(0xff5a7a3a));
        s.onValueChange = [this] { sendSettings(); };
        addAndMakeVisible(s);
    };
    setupTime(morphTime_, 2000.0, "Fixed morph time in ms (velocity mode OFF)");
    setupTime(minTime_, 2000.0, "Shortest morph in ms (velocity 127)");
    setupTime(maxTime_, 5000.0, "Longest morph in ms (velocity 1)");
    morphTime_.setSkewFactorFromMidPoint(100.0);
    maxTime_.setSkewFactorFromMidPoint(1000.0);

    lastLabel_.setText("Last: -", juce::dontSendNotification);
    lastLabel_.setFont(juce::Font(11.0f));
    lastLabel_.setColour(juce::Label::textColourId, juce::Colour(0xff9fd66b));
    lastLabel_.setTooltip("Last note received by TriggerVoice (verify C5 = MIDI 60 in FL)");
    addAndMakeVisible(lastLabel_);

    minLabel_.setText("Min", juce::dontSendNotification);
    minLabel_.setFont(juce::Font(11.0f));
    minLabel_.setColour(juce::Label::textColourId, juce::Colours::lightgrey);
    addAndMakeVisible(minLabel_);

    maxLabel_.setText("Max", juce::dontSendNotification);
    maxLabel_.setFont(juce::Font(11.0f));
    maxLabel_.setColour(juce::Label::textColourId, juce::Colours::lightgrey);
    addAndMakeVisible(maxLabel_);
}

void NotesPanel::paint(juce::Graphics& g)
{
    g.setColour(juce::Colour(0xff3a3a3e));
    g.fillRoundedRectangle(getLocalBounds().toFloat(), 6.0f);
}

void NotesPanel::resized()
{
    title_.setBounds(8, 2, 150, 16);
    baseLabel_.setBounds(8, 21, 30, 20);
    baseNote_.setBounds(38, 21, 76, 20);
    velMode_.setBounds(120, 21, 150, 20);
    timeLabel_.setBounds(8, 45, 30, 18);
    morphTime_.setBounds(38, 45, 94, 18);
    lastLabel_.setBounds(140, 45, 128, 18);
    minLabel_.setBounds(8, 66, 26, 18);
    minTime_.setBounds(34, 66, 98, 18);
    maxLabel_.setBounds(140, 66, 28, 18);
    maxTime_.setBounds(168, 66, 100, 18);
}

void NotesPanel::sendSettings()
{
    cached_.baseNote = baseNote_.getSelectedId() - 1;
    cached_.velocityMode = velMode_.getToggleState();
    cached_.morphTimeMs = static_cast<float>(morphTime_.getValue());
    cached_.minTimeMs = static_cast<float>(minTime_.getValue());
    cached_.maxTimeMs = static_cast<float>(maxTime_.getValue());
    plugin_.uiSetSettings(cached_);
}

void NotesPanel::refresh(const State& s, int lastNote, int lastVel)
{
    cached_ = s.settings;
    if (baseNote_.getSelectedId() != cached_.baseNote + 1)
        baseNote_.setSelectedId(cached_.baseNote + 1, juce::dontSendNotification);
    if (velMode_.getToggleState() != cached_.velocityMode)
        velMode_.setToggleState(cached_.velocityMode, juce::dontSendNotification);
    if (std::abs(morphTime_.getValue() - cached_.morphTimeMs) > 0.5)
        morphTime_.setValue(cached_.morphTimeMs, juce::dontSendNotification);
    if (std::abs(minTime_.getValue() - cached_.minTimeMs) > 0.5)
        minTime_.setValue(cached_.minTimeMs, juce::dontSendNotification);
    if (std::abs(maxTime_.getValue() - cached_.maxTimeMs) > 0.5)
        maxTime_.setValue(cached_.maxTimeMs, juce::dontSendNotification);

    morphTime_.setEnabled(!cached_.velocityMode);
    minTime_.setEnabled(cached_.velocityMode);
    maxTime_.setEnabled(cached_.velocityMode);

    lastLabel_.setText(lastNote >= 0
        ? "Last: " + noteName(lastNote) + " v" + juce::String(lastVel)
        : "Last: -", juce::dontSendNotification);
}

} // namespace bimbieras
