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

    // Time / Min / Max as drag-type ValueBoxes (E4). Engine clamps: Time/Min
    // 1..2000 ms, Max 1..5000 ms (and Max >= Min).
    auto setupBox = [this](ValueBox& box, double maxMs, const char* tip) {
        box.setRange(1.0, maxMs, 1.0);
        box.setSensitivity(1.0);   // 1 ms per pixel; Shift = 0.1 ms fine step
        box.setPrecision(0);
        box.setTooltip(tip);
        box.onValueChange = [this] { sendSettings(); };
        addAndMakeVisible(box);
    };
    setupBox(timeBox_, 2000.0, "Fixed morph time in ms (velocity mode OFF) - drag or double-click to type");
    setupBox(minBox_, 2000.0, "Shortest morph in ms (velocity 127)");
    setupBox(maxBox_, 5000.0, "Longest morph in ms (velocity 1)");

    timeLabel_.setText("Time", juce::dontSendNotification);
    minLabel_.setText("Min", juce::dontSendNotification);
    maxLabel_.setText("Max", juce::dontSendNotification);
    for (juce::Label* l : { &timeLabel_, &minLabel_, &maxLabel_ }) {
        l->setFont(juce::Font(11.0f));
        l->setColour(juce::Label::textColourId, juce::Colours::lightgrey);
        addAndMakeVisible(*l);
    }

    lastLabel_.setText("Last: -", juce::dontSendNotification);
    lastLabel_.setFont(juce::Font(11.0f));
    lastLabel_.setColour(juce::Label::textColourId, juce::Colour(0xff9fd66b));
    lastLabel_.setTooltip("Last note received by TriggerVoice (verify C5 = MIDI 60 in FL)");
    addAndMakeVisible(lastLabel_);
}

void NotesPanel::paint(juce::Graphics& g)
{
    g.setColour(juce::Colour(0xff3a3a3e));
    g.fillRoundedRectangle(getLocalBounds().toFloat(), 6.0f);
}

void NotesPanel::resized()
{
    const int w = getWidth();
    title_.setBounds(8, 2, w - 16, 15);
    baseLabel_.setBounds(8, 20, 30, 18);
    baseNote_.setBounds(40, 20, 92, 18);
    velMode_.setBounds(8, 41, w - 16, 18);
    timeLabel_.setBounds(8, 62, 32, 16);
    timeBox_.setBounds(42, 62, 62, 16);
    lastLabel_.setBounds(112, 62, w - 120, 16);
    minLabel_.setBounds(8, 82, 26, 16);
    minBox_.setBounds(36, 82, 60, 16);
    maxLabel_.setBounds(102, 82, 28, 16);
    maxBox_.setBounds(132, 82, 60, 16);
}

void NotesPanel::sendSettings()
{
    cached_.baseNote = baseNote_.getSelectedId() - 1;
    cached_.velocityMode = velMode_.getToggleState();
    cached_.morphTimeMs = static_cast<float>(timeBox_.getValue());
    cached_.minTimeMs = static_cast<float>(minBox_.getValue());
    cached_.maxTimeMs = static_cast<float>(maxBox_.getValue());
    plugin_.uiSetSettings(cached_);
}

void NotesPanel::refresh(const State& s, int lastNote, int lastVel)
{
    cached_ = s.settings;
    if (baseNote_.getSelectedId() != cached_.baseNote + 1)
        baseNote_.setSelectedId(cached_.baseNote + 1, juce::dontSendNotification);
    if (velMode_.getToggleState() != cached_.velocityMode)
        velMode_.setToggleState(cached_.velocityMode, juce::dontSendNotification);
    if (!timeBox_.isBusy() && timeBox_.getValue() != cached_.morphTimeMs)
        timeBox_.setValue(cached_.morphTimeMs);
    if (!minBox_.isBusy() && minBox_.getValue() != cached_.minTimeMs)
        minBox_.setValue(cached_.minTimeMs);
    if (!maxBox_.isBusy() && maxBox_.getValue() != cached_.maxTimeMs)
        maxBox_.setValue(cached_.maxTimeMs);

    timeBox_.setEnabled(!cached_.velocityMode);
    minBox_.setEnabled(cached_.velocityMode);
    maxBox_.setEnabled(cached_.velocityMode);

    lastLabel_.setText(lastNote >= 0
        ? "Last: " + noteName(lastNote) + " v" + juce::String(lastVel)
        : "Last: -", juce::dontSendNotification);
}

} // namespace bimbieras
