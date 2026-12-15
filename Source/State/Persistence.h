#pragma once

#include "Engine/StateTypes.h"

#include <juce_data_structures/juce_data_structures.h>

#include <objidl.h>

namespace bimbieras::persistence {

constexpr int kStateVersion = 4;   // v4: 12 fixed rows + LED masks, no min/max,
                                   // auto-cursor settings; v1-v3 load as default (D6)

juce::ValueTree stateToTree(const State& s);
bool treeToState(const juce::ValueTree& tree, State& out);

// Stream format: [int32 blockSize][ValueTree bytes] (SDK docs recommendation:
// version header + block length so unknown versions can be skipped).
bool saveToStream(IStream* stream, const State& s);
bool loadFromStream(IStream* stream, State& out);

} // namespace bimbieras::persistence