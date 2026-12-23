#pragma once

#include <cstdint>

namespace bimbieras {

// Compile-time capacities (GRILLING.md Q3/R2-Q2/R4-Q1). Fixed so the audio
// thread never allocates; active counts grow incrementally via "+".
constexpr int kMaxMacros      = 10;
constexpr int kMaxAssignments = 12;   // per macro
constexpr int kMaxSnapshots   = 25;   // 5x5 matrix view (2026-12-08, was 32)
constexpr int kMatrixSide     = 5;    // matrix view grid side
constexpr int kMaxOuts        = 60;   // NumOutCtrls, fixed at load; sequential 1..N
constexpr int kMaxCurvePoints = 16;   // stage 2d breakpoint curves

constexpr float kMaxSmoothingMs = 3000.f;

constexpr int kInitialSnapshots = 4;
constexpr int kInitialOuts      = 12;  // round 9 (D13): A1..A12 pre-assigned rows

// Note stack (D4): last-active-note. Polyphony is capped, never allocated.
constexpr int kMaxNoteStack  = 128;
constexpr int kNoteRingSize  = 64;    // power of two, MPSC note-on ring

constexpr int kNumParams = 15;        // 10 macro + Morph X/Y + AB Fader + Scene A/B Load

// Matches FL SDK FromMIDI_Max (1 << 30); engine stays SDK-free.
constexpr int kOutScale = 1 << 30;

// Emission baseline meaning "FL was never told anything about this out": the
// next computed value is adopted silently instead of jumping the target (#8).
constexpr intptr_t kOutNoBaseline = -1;

constexpr int kCommandRingSize = 512; // power of two
constexpr int kVoiceSlots      = 128;

constexpr float kSmoothEps = 1e-4f;

} // namespace bimbieras