#pragma once

#include "fp_cplug.h"

#include "Engine/Engine.h"
#include "Bridge/PluginParams.h"

#include <atomic>
#include <memory>

// --- E1 diagnostics (PLAN.md D12): flip to 1 for the FL link-loss experiments ---
// BIMBIERAS_DEBUG_LOG: CRT fprintf trace to %TEMP%\bimbieras_log.txt.
// BIMBIERAS_REASSERT:  NewTick re-sends OnControllerChanged for all active Outs
//                      every 250 ms (candidate fix for channel-rack link override).
// E1 result (2026-12-15, user FL 2026 tests): REASSERT=1 revived the link in
// Patcher but NOT in the channel rack (the link still shows in the target menu,
// and re-Applying it in the link dialog restores it). No host API exists to
// re-arm a link (SDK has FHD_KillIntCtrl only), so this stays OFF and the
// limitation is documented (README "FL channel rack link override").
#ifndef BIMBIERAS_DEBUG_LOG
#define BIMBIERAS_DEBUG_LOG 0
#endif
#ifndef BIMBIERAS_REASSERT
#define BIMBIERAS_REASSERT 0
#endif

namespace bimbieras {

class PluginEditor;

class BimbierasPlugin : public TCPPFruityPlug {
public:
    BimbierasPlugin(int Tag, TFruityPlugHost* Host);
    ~BimbierasPlugin() override;

    // --- TFruityPlug ---
    void _stdcall DestroyObject() override;
    intptr_t _stdcall Dispatcher(intptr_t ID, intptr_t Index, intptr_t Value) override;
    void _stdcall Idle_Public() override;
    void _stdcall SaveRestoreState(IStream* Stream, BOOL Save) override;
    void _stdcall GetName(int Section, int Index, int Value, char* Name) override;
    int _stdcall ProcessEvent(int EventID, int EventValue, int Flags) override;
    int _stdcall ProcessParam(int Index, int Value, int RECFlags) override;
    void _stdcall Eff_Render(PWAV32FS SourceBuffer, PWAV32FS DestBuffer, int Length) override;
    void _stdcall Gen_Render(PWAV32FS DestBuffer, int& Length) override;
    void _stdcall NewTick() override;
    TVoiceHandle _stdcall TriggerVoice(PVoiceParams VoiceParams, intptr_t SetTag) override;
    void _stdcall Voice_Release(TVoiceHandle Handle) override;
    void _stdcall Voice_Kill(TVoiceHandle Handle) override;

    // --- UI API (GUI thread only) ---
    bool uiReadState(State& s, float outVals[kMaxOuts]) { return engine_.readMirror(s, outVals); }
    void uiSetMacro(int i, float v);
    void uiSetFader(float v);
    void uiSetMorphXY(float x, float y);
    bool uiCommand(const Command& c);
    void uiSetSettings(const Settings& st);
    void uiShowParamMenu(int paramIndex);   // FL standard RMB menu (Link/Automate/...)
    void uiEditorResized();                 // FHD_EditorResized after a plugin-driven resize
    void flushHostNotifications();
    int lastNote() const { return lastNote_.load(std::memory_order_relaxed); }
    int lastVel() const { return lastVel_.load(std::memory_order_relaxed); }

private:
    void showEditor(HWND parentHWND);
    void hideEditor();
    void queueParamNotify(int i, float v);
    void syncParamMirror(int idx, float v);

    Engine engine_;
    std::unique_ptr<PluginEditor> editor_;
    static int juceRefCount_;

    std::atomic<float> samplesPerTick_ { 128.f };
    std::atomic<float> sampleRate_ { 44100.f };

    // Host-queryable parameter values (updated on the mixing thread).
    std::atomic<float> paramMirror_[kNumParams] = {};
    std::atomic<uint64_t> outMaskMirror_ { 0 };

    // Internal parameter changes (fader/recall/morph/scenes) -> OnParamChanged
    // on the GUI thread.
    std::atomic<float> notifyValue_[kNumParams] = {};
    std::atomic<uint32_t> notifyMask_ { 0 };

    // Last triggered note (2b): lets the user verify the Pitch->note mapping in FL.
    std::atomic<int> lastNote_ { -1 };
    std::atomic<int> lastVel_ { 0 };

    // Voice slots: unique handles; note->snapshot morph follows the note stack.
    std::atomic_flag voiceSlots_[kVoiceSlots] = {};
    std::atomic<int> voiceNote_[kVoiceSlots] = {};

#if BIMBIERAS_REASSERT
    float reassertTimer_ = 0.f;   // mixing thread only (NewTick)
#endif
};

} // namespace bimbieras
