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
    void triggerNote(int note, int vel127);  // 2b, last-note-wins single slot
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
    void applyCommand(const Command& c);
    void applyFader();
    void loadScene(bool isA, int slot);
    void evaluateSurface();
    void cancelMorphGlide();
    void recompute();
    void publishMirror();

    State state_;
    float outVals_[kMaxOuts] = {};
    intptr_t lastSent_[kMaxOuts] = {};
    bool  firstTick_ = true;
    bool  mirrorDirty_ = true;

    // Smoothing glides the X/Y cursor only; macros and the A/B fader stay
    // real-time. Any other macro writer cancels the glide (snaps to target).
    float morphTargetX_ = 0.5f, morphTargetY_ = 0.5f;
    bool  morphGlide_ = false;

    MorphSurface surface_;

    // Note-triggered morph (2b): transient, not serialized.
    bool  noteMorphActive_ = false;
    int   noteMorphTarget_ = 0;
    float noteMorphFrom_[kMaxMacros] = {};
    float noteMorphElapsed_ = 0.f;
    float noteMorphDuration_ = 0.f;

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

    // Note event: packed (note + 1000) | (vel << 32); 0 = none. Last-note-wins.
    std::atomic<uint64_t> noteEvent_ { 0 };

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
