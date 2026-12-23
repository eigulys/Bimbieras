#pragma once

#include "StateTypes.h"
#include "MorphSurface.h"

#include <atomic>
#include <cstdint>

namespace bimbieras {

// Math engine: pure C++17, no FL/JUCE dependencies, no heap allocation and
// no locks on the audio path (PROJECT.md §5.2).
//
// Threading:
//   - tick() runs on the mixing thread (NewTick).
//   - set*Input/triggerNote/requestFlush are MPSC-safe (host + GUI).
//   - pushCommand/requestFullState are GUI-thread only (single producer).
//   - readMirror is GUI-thread safe (seqlock).
//   - outValue/take*Mask/macroValue are mixing-thread only, after tick().
//   - lastSent_ (emission baselines, #8) is mixing-thread only: written by
//     recompute()/resetOutBaselines(), read by the NewTick send path.
class Engine {
public:
    void init(const State& s);
    void tick(float dtSeconds);

    // Inputs
    void setMacroInput(int i, float v);
    void setFaderInput(float v);
    void setMorphXInput(float v);            // 2c surface cursor
    void setMorphYInput(float v);
    void setSceneInput(bool isA, int slot);  // 2a scene load (R2-Q6 rule in tick)
    void triggerNote(int note, int vel127);  // 2b, note stack push (D4)
    void releaseNote(int note);              // 2b/D4: note-off -> retriggers newest remaining note
    bool pushCommand(const Command& c);      // false if the ring is full
    void requestFullState(const State& s);   // SaveRestoreState load
    void requestFlush();                     // FPD_Flush: break smoothing continuity

    // Outputs (mixing thread, after tick)
    float    outValue(int i) const { return outVals_[i]; }
    intptr_t outSdkValue(int i) const;
    uint64_t takeOutChangedMask() { return outChangedMask_.exchange(0, std::memory_order_acq_rel); }
    uint32_t takeInternalMacroMask() { return internalMacroMask_.exchange(0, std::memory_order_acq_rel); }
    float    macroValue(int i) const { return state_.macros[i]; }
    float    faderValue() const { return state_.fader; }
    int      sceneA() const { return state_.aSlot; }
    int      sceneB() const { return state_.bSlot; }
    float    morphX() const { return state_.morphX; }
    float    morphY() const { return state_.morphY; }
    uint32_t macroMask() const { return state_.macroActive; }
    uint64_t outMask() const { return state_.outActive; }

    // GUI: consistent snapshot (seqlock); returns false if it could not settle.
    bool readMirror(State& s, float outVals[kMaxOuts]) const;

private:
    // Which source last drove the macros (#7). A takeover by a different
    // source glides from the current effective values to the new target over
    // smoothingMs (retargeting while the source keeps writing); the same
    // source in steady state writes instantly. Knobs always write instantly.
    enum class Drive : uint8_t { None, Surface, AB, Note, Knob };

    void applyCommand(const Command& c);
    void applyFader();
    void loadScene(bool isA, int slot);
    bool surfaceValues(float x, float y, float out[kMaxMacros]) const;
    void evaluateSurface();
    void writeMacros(const float target[kMaxMacros], Drive src);
    void startModeGlide();
    void cancelModeGlide();
    void cancelMorphGlide();
    void recompute();
    void resetOutBaselines();
    void publishMirror();

    // Note stack (D4) + per-note morph start. Mixing thread only.
    void pushNoteStack(int note, int vel);
    bool removeNoteStack(int note);   // true if the newest entry was dropped
    void startNoteMorph(int note, int vel);
    void tickAutoBall(float dt);

    State state_;
    float outVals_[kMaxOuts] = {};
    // Last SDK value handed to FL, or kOutNoBaseline when the out has no
    // baseline yet (never fed / frozen / inactive) - emit only on real changes (#8).
    intptr_t lastSent_[kMaxOuts] = {};
    bool  firstTick_ = true;
    bool  mirrorDirty_ = true;

    // Smoothing glides the X/Y cursor only; macros and the A/B fader stay
    // real-time. Any other macro writer cancels the glide (snaps to target).
    float morphTargetX_ = 0.5f, morphTargetY_ = 0.5f;
    bool  morphGlide_ = false;

    MorphSurface surface_;

    Drive drive_ = Drive::None;

    // Macro glide (#7): view switch / Auto ON / drive-source takeover. Smooth-
    // step from the effective values at the start to the target over
    // smoothingMs; the owning source retargets it while it runs. Knob writes
    // and flush cancel it (snap to target); note morph hands over from current.
    bool  modeGlideActive_ = false;
    float modeGlideFrom_[kMaxMacros] = {};
    float modeGlideTo_[kMaxMacros] = {};
    float modeGlideElapsed_ = 0.f;
    float modeGlideDuration_ = 0.f;

    // Note-triggered morph (2b): transient, not serialized.
    bool  noteMorphActive_ = false;
    int   noteMorphTarget_ = 0;
    float noteMorphFrom_[kMaxMacros] = {};
    float noteMorphElapsed_ = 0.f;
    float noteMorphDuration_ = 0.f;

    // Note stack (D4): newest held note on top; note-off retriggers it, an
    // empty stack holds the current macro position. Mixing thread only.
    struct NoteEntry { int note = 0; int vel = 0; };
    NoteEntry noteStack_[kMaxNoteStack] = {};
    int       noteStackSize_ = 0;

    std::atomic<uint64_t> outChangedMask_ { 0 };
    std::atomic<uint32_t> internalMacroMask_ { 0 };

    // MPSC parameter inputs: value + dirty bit (last-writer-wins, Q7).
    // inputMask bits: 0..9 macro, 10 fader, 11 morphX, 12 morphY, 13 sceneA, 14 sceneB.
    std::atomic<float>    macroInput_[kMaxMacros] = {};
    std::atomic<float>    faderInput_ { 0.f };
    std::atomic<float>    morphXInput_ { 0.5f };
    std::atomic<float>    morphYInput_ { 0.5f };
    std::atomic<int>      sceneAInput_ { -1 };
    std::atomic<int>      sceneBInput_ { -1 };
    std::atomic<uint32_t> inputMask_ { 0 };

    // Note events: MPSC ring of packed (note + 1000) | (vel << 32), 0 = empty
    // (the packed value is never 0 because note + 1000 >= 1000); note-offs are
    // a 128-bit set so no slot allocation or locking is needed on the GM path.
    std::atomic<uint64_t> noteOnRing_[kNoteRingSize] = {};
    std::atomic<uint32_t> noteOnWrite_ { 0 };
    std::atomic<uint32_t> noteOnRead_ { 0 };
    std::atomic<uint64_t> noteOffMask_[2] = {};

    // Autonomous X/Y cursor (D9/#4): transient physics, driven from tick().
    // ballSpeed_ glides after ballSpeedTarget_; a wall bounce retargets it
    // (autoInertia swing) and both relax back to autoSpeed.
    float ballX_ = 0.5f, ballY_ = 0.5f;
    float ballDirX_ = 1.f, ballDirY_ = 0.f;
    float ballSpeed_ = 0.25f, ballSpeedTarget_ = 0.25f;

    // SPSC command ring (GUI -> audio)
    Command ring_[kCommandRingSize];
    std::atomic<uint32_t> ringHead_ { 0 };
    std::atomic<uint32_t> ringTail_ { 0 };

    // Full-state handoff (SaveRestoreState)
    struct alignas(64) PendingFull {
        State s;
        std::atomic<bool> ready { false };
    } pendingFull_;

    std::atomic<bool> flushFlag_ { false };

    // Seqlock mirror (audio writes, GUI reads)
    struct MirrorData {
        State s;
        float outs[kMaxOuts];
    } mirror_;
    std::atomic<uint32_t> mirrorSeq_ { 0 };
};

} // namespace bimbieras
