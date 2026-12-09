#pragma once

#include "Engine/Capacity.h"

namespace bimbieras {

// Automatable parameter indices — stable across stages (ARCHITECTURE.md §4).
enum ParamIndex {
    ParamMacroBase  = 0,    // 0..9  Macro 1..10
    ParamMorphX     = 10,   // 2c morph surface cursor
    ParamMorphY     = 11,   // 2c
    ParamABFader    = 12,   // MVP
    ParamSceneALoad = 13,   // 2a, value = snapshot slot + 1 (1..25)
    ParamSceneBLoad = 14,   // 2a
};

inline bool isMacroParam(int idx) { return idx >= 0 && idx < kMaxMacros; }
inline bool isSceneParam(int idx) { return idx == ParamSceneALoad || idx == ParamSceneBLoad; }

// Assignment-point label: slot 0 -> "A1" ... slot 59 -> "A60". Same names on
// the FL side (FPN_OutCtrl) and in the UI, so links are easy to match.
inline int outNumber(int i) { return i + 1; }

} // namespace bimbieras
