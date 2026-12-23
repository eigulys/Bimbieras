#pragma once

#include "Engine/Curve.h"
#include "Engine/StateTypes.h"

#include <juce_data_structures/juce_data_structures.h>

#include <vector>

namespace bimbieras {

// Global curve preset bank (round 9, D8): named breakpoint curves shared by
// every macro/row, stored outside the .flp in %APPDATA%\Bimbieras so they
// survive projects. Capped at kMaxEntries; saving an existing name overwrites
// it (R10-Q1), saving a new name when full is refused.
// UI-layer helper: JUCE core/data-structures only, no GUI, no engine state.
class CurvePresets {
public:
    static constexpr int kMaxEntries = 99;
    static constexpr int kMaxNameLength = 40;

    struct Entry {
        juce::String name;
        CurvePoint pts[kMaxCurvePoints] = {};
        int count = 0;
    };

    CurvePresets() : file_(defaultFile()) {}
    explicit CurvePresets(const juce::File& f) : file_(f) {}

    static juce::File defaultFile();

    // Re-reads the bank. A missing file is an empty bank; an unreadable or
    // foreign file leaves the previous contents untouched (returns false) so a
    // later save() cannot wipe a bank we merely failed to parse.
    bool load();
    bool save() const;

    int numEntries() const { return static_cast<int>(entries_.size()); }
    bool isFull() const { return numEntries() >= kMaxEntries; }
    const Entry* entry(int i) const
    {
        return (i >= 0 && i < numEntries()) ? &entries_[static_cast<size_t>(i)] : nullptr;
    }
    // Case-insensitive lookup, -1 when absent.
    int indexOf(const juce::String& name) const;

    // Adds (or overwrites an existing name) and persists. False on invalid
    // input, on a new name that would exceed the cap, or on a write error.
    bool addOrReplace(const juce::String& name, const CurvePoint* pts, int n);
    // Drops an entry and persists immediately (R10-Q2: no confirmation).
    bool removeAt(int index);

    const juce::File& file() const { return file_; }
    void setFile(const juce::File& f) { file_ = f; }

private:
    juce::ValueTree toTree() const;
    static bool parse(const juce::ValueTree& root, std::vector<Entry>& out);

    juce::File file_;
    std::vector<Entry> entries_;
};

} // namespace bimbieras
