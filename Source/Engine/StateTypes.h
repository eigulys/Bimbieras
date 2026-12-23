#pragma once

#include "Capacity.h"

#include <cmath>
#include <cstdint>

namespace bimbieras {

struct CurvePoint {
    float x = 0.f, y = 0.f;
};

// One assignment row (round 9, D2/D3/D6): 12 fixed rows per macro, each pre
// bound to A(row+1). `active` is the row LED; min/max are gone - the transfer
// curve (including its free endpoints) defines the whole range.
struct Assignment {
    int   out   = 0;
    int   curve = 0;
    int   pointCount = 0;                 // 0 = pure preset formula (v1 compatible)
    bool  active = false;
    CurvePoint points[kMaxCurvePoints] = {};
};

struct Snapshot {
    float values[kMaxMacros] = {};
    float x = 0.5f, y = 0.5f;             // morph surface position (2c), y up
};

struct Settings {
    float smoothingMs  = 10.f;   // 0 = off, max 3000 (Q11)
    int   baseNote     = 60;     // stage 2b
    bool  velocityMode = false;  // stage 2b (R2-Q7)
    float morphTimeMs  = 100.f;  // stage 2b, 1..2000; also snapshot recall morph time
    float minTimeMs    = 10.f;   // stage 2b, 10 ms @ vel 127
    float maxTimeMs    = 1000.f; // stage 2b, 1000 ms @ vel 1
    int   gridDivisions = 12;    // stage 2d, 2..32
    bool  gridSnap      = true;  // stage 2d
    int   morphView     = 0;     // 0 = free X/Y placement, 1 = fixed 5x5 matrix

    // Autonomous X/Y cursor (round 9 D9, redesigned by #4) - transient physics
    // lives in Engine. Physical units here; the UI shows a 0-100 scale.
    bool  autoMorphOn = false;
    float autoSpeed   = 0.25f;   // units/second, 0.05..2
    float autoInertia = 0.5f;    // -1..1 post-bounce speed swing (+ decays, - grows)
    float autoSpin    = 0.f;     // -360..360 deg/second continuous turn rate
};

// Full plugin state. POD, fixed arrays — the audio thread owns this copy;
// the GUI reads it only through the engine's seqlock mirror.
struct State {
    uint32_t macroActive = 0;              // bitmask, slot indices are stable
    float    macros[kMaxMacros] = {};
    int      assignCount[kMaxMacros] = {};
    Assignment assigns[kMaxMacros][kMaxAssignments] = {};

    uint32_t snapshotActive = 0;
    Snapshot snapshots[kMaxSnapshots] = {};

    uint64_t outActive = 0;                // 60 slots -> 64-bit mask; hidden slots keep their index

    int   aSlot = 0;                       // scene A/B = snapshot slot references (R2-Q6)
    int   bSlot = 1;
    float fader = 0.f;
    int   armedScene = -1;                 // transient: -1 none, 0 = Load A armed, 1 = Load B

    float morphX = 0.5f, morphY = 0.5f;    // morph surface cursor (2c)

    Settings settings;
};

State makeDefaultState();

// Default morph-surface placement: circle by creation order (R3-Q2).
inline void defaultSnapshotPos(int order, float& x, float& y)
{
    const float ang = 6.28318530718f * static_cast<float>(order % 8) / 8.f - 1.57079632679f;
    const float r = 0.36f - 0.12f * static_cast<float>(order / 8);
    x = 0.5f + r * std::cos(ang);
    y = 0.5f + r * std::sin(ang);
    x = x < 0.04f ? 0.04f : (x > 0.96f ? 0.96f : x);
    y = y < 0.04f ? 0.04f : (y > 0.96f ? 0.96f : y);
}

// Matrix view: slot i sits at row i/5, col i%5 (S1 top-left), cell centers.
// Free-mode x/y stay stored untouched; the view only overrides evaluation.
inline void matrixSnapshotPos(int slot, float& x, float& y)
{
    const float side = static_cast<float>(kMatrixSide);
    x = (static_cast<float>(slot % kMatrixSide) + 0.5f) / side;
    y = 1.f - (static_cast<float>(slot / kMatrixSide) + 0.5f) / side;
}

enum class CmdType : uint8_t {
    SetFaderAB,        // a = A slot, b = B slot; -1 = keep. Scene load rule R2-Q6
    SetMacroActive,    // a = macro slot, x = 0/1 (D2: deactivating keeps assignments + FL links)
    AddSnapshot,       // activates lowest free slot, captures current macros
    RemoveSnapshot,    // a = slot
    CaptureSnapshot,   // a = slot; overwrite with current macros
    RecallSnapshot,    // a = slot; write snapshot into macros (instant in Matrix, D5)
    SetAssignActive,   // a = macro, b = row, x = 0/1 (row LED, D2/D3)
    SetAssignment,     // a = macro, b = row index; out/curve
    AddOut,            // activates the lowest free out slot
    RemoveOut,         // a = slot; rows targeting it deactivate (curve kept)
    SetOutCount,       // a = count; outs 1..a active (sequential), rest cleared
    SetArmScene,       // a = -1 disarm, 0 arm Load A, 1 arm Load B
    SetSettings,       // settings field
    SetSnapshotPos,    // a = slot; x/y = morph surface position (2c)
    SetCurvePoints,    // a = macro, b = assignment; pts/ptCount (2d)
};

struct Command {
    CmdType  type = CmdType::SetSettings;
    int      a = 0, b = 0;
    int      out = 0, curve = 0;
    float    x = 0.f, y = 0.f;
    Settings settings;
    int      ptCount = 0;
    CurvePoint pts[kMaxCurvePoints] = {};
};

inline float clamp01(float v) { return v < 0.f ? 0.f : (v > 1.f ? 1.f : v); }

template<typename M>
inline M lowMask(int n)
{
    return n >= static_cast<int>(sizeof(M) * 8) ? ~M(0) : ((M(1) << n) - M(1));
}

template<typename M>
inline int firstFreeSlot(M mask, int capacity)
{
    for (int i = 0; i < capacity; ++i)
        if ((mask & (M(1) << i)) == 0)
            return i;
    return -1;
}

template<typename M>
inline int firstActiveSlot(M mask, int capacity)
{
    for (int i = 0; i < capacity; ++i)
        if (mask & (M(1) << i))
            return i;
    return -1;
}

template<typename M>
inline int activeCount(M mask)
{
    int n = 0;
    for (int i = 0; i < static_cast<int>(sizeof(M) * 8); ++i)
        if (mask & (M(1) << i))
            ++n;
    return n;
}

} // namespace bimbieras
