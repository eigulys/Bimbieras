#pragma once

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

constexpr int kInitialMacros    = 4;
constexpr int kInitialSnapshots = 4;
constexpr int kInitialOuts      = 4;

constexpr int kNumParams = 15;        // 10 macro + Morph X/Y + AB Fader + Scene A/B Load

// Matches FL SDK FromMIDI_Max (1 << 30); engine stays SDK-free.
constexpr int kOutScale = 1 << 30;

constexpr int kCommandRingSize = 512; // power of two
constexpr int kVoiceSlots      = 128;

constexpr float kSmoothEps = 1e-4f;

} // namespace bimbieras