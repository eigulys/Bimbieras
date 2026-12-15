#include "BimbierasPlugin.h"
#include "UI/PluginEditor.h"
#include "State/Persistence.h"

#include "fp_extra.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <intrin.h>

namespace bimbieras {

#if BIMBIERAS_DEBUG_LOG
// Debug-only trace: UCRT FILE-level locking makes concurrent fprintf from the
// mixing/GUI threads safe; no juce::File, no heap beyond the one-time fopen.
static FILE* bimbierasLog()
{
    static FILE* f = []() -> FILE* {
        char dir[MAX_PATH];
        const DWORD n = GetTempPathA(MAX_PATH, dir);
        if (n == 0 || n >= MAX_PATH)
            return nullptr;
        char path[MAX_PATH + 32];
        std::snprintf(path, sizeof(path), "%sbimbieras_log.txt", dir);
        FILE* fp = nullptr;
        if (fopen_s(&fp, path, "a") != 0)
            return nullptr;
        std::fprintf(fp, "\n=== session tick=%llu ===\n", GetTickCount64());
        std::fflush(fp);
        return fp;
    }();
    return f;
}
#define BIM_LOG(...) do { FILE* f_ = bimbierasLog(); \
    if (f_) { std::fprintf(f_, __VA_ARGS__); std::fflush(f_); } } while (0)
#else
#define BIM_LOG(...) ((void)0)
#endif

static HINSTANCE gDLLInstance = nullptr;

static char sLongName[]  = "Bimbieras";
static char sShortName[] = "Bimb";

static TFruityPlugInfo gPluginInfo = {
    CurrentSDKVersion,
    sLongName,
    sShortName,
    FPF_Type_FullGen | FPF_WantNewTick | FPF_CantSmartDisable | FPF_NoProcess,
    kNumParams,
    0,              // DefPoly: infinite, FL manages voices
    kMaxOuts,       // NumOutCtrls: fixed at load (R4-Q1), unused slots hidden
    0,              // NumOutVoices: not a VFX plugin
    { 0 }
};

static int floatToRaw(float f) { int32_t i; std::memcpy(&i, &f, sizeof(i)); return i; }
static float rawToFloat(int i) { float f; std::memcpy(&f, &i, sizeof(f)); return f; }

static int lowestBit(uint32_t& mask)
{
    unsigned long idx;
    _BitScanForward(&idx, mask);
    mask &= mask - 1;
    return static_cast<int>(idx);
}

static int lowestBit64(uint64_t& mask)
{
    unsigned long idx;
    _BitScanForward64(&idx, mask);
    mask &= mask - 1;
    return static_cast<int>(idx);
}

int BimbierasPlugin::juceRefCount_ = 0;

BimbierasPlugin::BimbierasPlugin(int Tag, TFruityPlugHost* Host)
    : TCPPFruityPlug(Tag, Host, gDLLInstance)
{
    Info = &gPluginInfo;
    engine_.init(makeDefaultState());
    outMaskMirror_.store(engine_.outMask(), std::memory_order_relaxed);
    paramMirror_[ParamSceneALoad].store(static_cast<float>(engine_.sceneA() + 1), std::memory_order_relaxed);
    paramMirror_[ParamSceneBLoad].store(static_cast<float>(engine_.sceneB() + 1), std::memory_order_relaxed);
    paramMirror_[ParamMorphX].store(engine_.morphX(), std::memory_order_relaxed);
    paramMirror_[ParamMorphY].store(engine_.morphY(), std::memory_order_relaxed);
}

BimbierasPlugin::~BimbierasPlugin() = default;

void _stdcall BimbierasPlugin::DestroyObject()
{
    hideEditor();
    TCPPFruityPlug::DestroyObject();   // deletes this
}

// --- editor lifecycle (ModulatorX pattern: lazy JUCE init on the GUI thread) ---

void BimbierasPlugin::showEditor(HWND parentHWND)
{
    if (juceRefCount_++ == 0)
        juce::initialiseJuce_GUI();

    if (editor_ == nullptr) {
        editor_ = std::make_unique<PluginEditor>(*this);
        editor_->addToDesktop(0, reinterpret_cast<void*>(parentHWND));
        EditorHandle = reinterpret_cast<HWND>(editor_->getWindowHandle());
    }
    editor_->setVisible(true);
}

void BimbierasPlugin::hideEditor()
{
    if (editor_ != nullptr) {
        editor_->setVisible(false);
        editor_->removeFromDesktop();
        editor_.reset();
        EditorHandle = nullptr;
        if (--juceRefCount_ == 0)
            juce::shutdownJuce_GUI();
    }
}

// --- host messages ---

intptr_t _stdcall BimbierasPlugin::Dispatcher(intptr_t ID, intptr_t Index, intptr_t Value)
{
    BIM_LOG("Dispatcher ID=%lld Index=%lld Value=%lld\n",
            (long long)ID, (long long)Index, (long long)Value);
    switch (ID) {
        case FPD_ShowEditor:
            if (Value != 0)
                showEditor(reinterpret_cast<HWND>(Value));
            else
                hideEditor();
            return 0;
        case FPD_GetParamInfo:
            return PI_Float;
        case FPD_WindowMinMax: {
            // Free resize: min/max editor size + 1px steps (SDK: Left/Top = min
            // width/height, Right/Bottom = max; Value = sizing snap point).
            if (Index != 0) {
                RECT* r = reinterpret_cast<RECT*>(Index);
                r->left   = PluginEditor::kMinWidth;
                r->top    = PluginEditor::kMinHeight;
                r->right  = PluginEditor::kMaxWidth;
                r->bottom = PluginEditor::kMaxHeight;
            }
            if (Value != 0) {
                POINT* p = reinterpret_cast<POINT*>(Value);
                p->x = 1;
                p->y = 1;
            }
            return 1;
        }
        case FPD_SetSampleRate:
            if (Value > 0)
                sampleRate_.store(static_cast<float>(Value), std::memory_order_relaxed);
            return 0;
        case FPD_SetSamplesPerTick: {
            const float spt = rawToFloat(static_cast<int>(Value));
            if (spt > 0.f)
                samplesPerTick_.store(spt, std::memory_order_relaxed);
            return 0;
        }
        case FPD_Flush:
            engine_.requestFlush();
            return 0;
        default:
            return TCPPFruityPlug::Dispatcher(ID, Index, Value);
    }
}

void _stdcall BimbierasPlugin::Idle_Public()
{
    flushHostNotifications();
}

int _stdcall BimbierasPlugin::ProcessEvent(int EventID, int EventValue, int Flags)
{
    return 0;
}

int _stdcall BimbierasPlugin::ProcessParam(int Index, int Value, int RECFlags)
{
    BIM_LOG("ProcessParam idx=%d val=%d rec=0x%x\n", Index, Value, (unsigned)RECFlags);
    if (Index < 0 || Index >= kNumParams)
        return 0;

    // Current value in the convention the host asked for.
    auto currentValue = [&]() -> int {
        const float v = paramMirror_[Index].load(std::memory_order_relaxed);
        return (RECFlags & REC_FromMIDI)
            ? static_cast<int>(v * static_cast<float>(FromMIDI_Max))
            : floatToRaw(v);
    };

    if (RECFlags & REC_GetValue)
        return currentValue();

    if (RECFlags & REC_UpdateValue) {
        if ((RECFlags & REC_InternalCtrl) == 0) {   // feedback guard (reflex tutorial)
            const float v = (RECFlags & REC_FromMIDI)
                ? static_cast<float>(Value) * FromMIDI_Div
                : rawToFloat(Value);
            if (isMacroParam(Index)) {
                engine_.setMacroInput(Index, clamp01(v));
                paramMirror_[Index].store(clamp01(v), std::memory_order_relaxed);
            } else if (Index == ParamABFader) {
                engine_.setFaderInput(clamp01(v));
                paramMirror_[Index].store(clamp01(v), std::memory_order_relaxed);
            } else if (Index == ParamMorphX) {
                engine_.setMorphXInput(clamp01(v));
                paramMirror_[Index].store(clamp01(v), std::memory_order_relaxed);
            } else if (Index == ParamMorphY) {
                engine_.setMorphYInput(clamp01(v));
                paramMirror_[Index].store(clamp01(v), std::memory_order_relaxed);
            } else if (isSceneParam(Index)) {
                // Discrete 1..25 = snapshot slot + 1; invalid slots ignored (R3-Q5).
                const int slot = static_cast<int>(std::lround(v)) - 1;
                if (slot >= 0 && slot < kMaxSnapshots) {
                    engine_.setSceneInput(Index == ParamSceneALoad, slot);
                    paramMirror_[Index].store(static_cast<float>(slot + 1), std::memory_order_relaxed);
                }
            }
        }
        if (RECFlags & REC_ShowHint) {
            const float v = paramMirror_[Index].load(std::memory_order_relaxed);
            if (isSceneParam(Index)) {
                char hint[32];
                const int s = static_cast<int>(std::lround(v));
                std::snprintf(hint, sizeof(hint), s >= 1 ? "S%d" : "-", s);
                ShowHintMsg(hint);
            } else {
                ShowHintMsg_Percent(static_cast<int>(v * 100.f), 100);
            }
        }
        return currentValue();
    }

    if (RECFlags & REC_FromMIDI)
        return currentValue();
    return Value;
}

void _stdcall BimbierasPlugin::GetName(int Section, int Index, int Value, char* Name)
{
    Name[0] = '\0';
    switch (Section) {
        case FPN_Param: {
            // All 10 macro params are permanent now (D2): an inactive macro is
            // still linkable/automatable, it just emits nothing, so its name
            // stays visible and existing FL links survive a toggle.
            if (isMacroParam(Index))
                std::snprintf(Name, 256, "Macro %d", Index + 1);
            else {
                switch (Index) {
                    case ParamMorphX:     std::snprintf(Name, 256, "Morph X"); break;
                    case ParamMorphY:     std::snprintf(Name, 256, "Morph Y"); break;
                    case ParamABFader:    std::snprintf(Name, 256, "AB Fader"); break;
                    case ParamSceneALoad: std::snprintf(Name, 256, "Scene A Load"); break;
                    case ParamSceneBLoad: std::snprintf(Name, 256, "Scene B Load"); break;
                    default: break;
                }
            }
            break;
        }
        case FPN_OutCtrl: {
            if (Index >= 0 && Index < kMaxOuts
                && (outMaskMirror_.load(std::memory_order_relaxed) & (1ull << Index)))
                std::snprintf(Name, 256, "A%d", outNumber(Index));
            break;
        }
        case FPN_ParamValue: {
            const int idx = (Index >= 0 && Index < kNumParams) ? Index : 0;
            const float v = paramMirror_[idx].load(std::memory_order_relaxed);
            if (isSceneParam(idx)) {
                const int s = static_cast<int>(std::lround(v));
                if (s >= 1)
                    std::snprintf(Name, 256, "S%d", s);
            } else {
                std::snprintf(Name, 256, "%d %%", static_cast<int>(v * 100.f));
            }
            break;
        }
        default:
            break;
    }
}

void _stdcall BimbierasPlugin::SaveRestoreState(IStream* Stream, BOOL Save)
{
    if (Stream == nullptr)
        return;
    if (Save) {
        State s;
        float outs[kMaxOuts];
        if (engine_.readMirror(s, outs))
            persistence::saveToStream(Stream, s);
    } else {
        State s;
        if (persistence::loadFromStream(Stream, s))
            engine_.requestFullState(s);
    }
}

// --- audio path ---

void _stdcall BimbierasPlugin::Eff_Render(PWAV32FS, PWAV32FS, int)
{
    // Generator: never called.
}

void _stdcall BimbierasPlugin::Gen_Render(PWAV32FS, int& Length)
{
    Length = 0;   // silent controller (Osc3_VC precedent; mandatory override)
}

void _stdcall BimbierasPlugin::NewTick()
{
    const float spt = samplesPerTick_.load(std::memory_order_relaxed);
    const float sr = sampleRate_.load(std::memory_order_relaxed);
    const float dt = (spt > 0.f && sr > 0.f) ? spt / sr : 128.f / 44100.f;

    engine_.tick(dt);

    uint64_t changed = engine_.takeOutChangedMask();
    while (changed != 0) {
        const int i = lowestBit64(changed);
        const intptr_t v = engine_.outSdkValue(i);
        BIM_LOG("NewTick send out=%d raw=%lld val=%.4f\n",
                i, (long long)v, rawToFloat(static_cast<int>(v)));
        PlugHost->OnControllerChanged(HostTag, i, v);
    }

#if BIMBIERAS_REASSERT
    // D12 candidate fix: FL's global link manager can orphan a channel-rack
    // link after a manual target tweak; periodic re-assert revives it.
    reassertTimer_ += dt;
    if (reassertTimer_ >= 0.25f) {
        reassertTimer_ = 0.f;
        const uint64_t active = engine_.outMask();
        for (int i = 0; i < kMaxOuts; ++i) {
            if (active & (1ull << i))
                PlugHost->OnControllerChanged(HostTag, i, engine_.outSdkValue(i));
        }
    }
#endif

    for (int i = 0; i < kMaxMacros; ++i)
        paramMirror_[i].store(engine_.macroValue(i), std::memory_order_relaxed);
    paramMirror_[ParamABFader].store(engine_.faderValue(), std::memory_order_relaxed);
    syncParamMirror(ParamMorphX, engine_.morphX());
    syncParamMirror(ParamMorphY, engine_.morphY());
    syncParamMirror(ParamSceneALoad, static_cast<float>(engine_.sceneA() + 1));
    syncParamMirror(ParamSceneBLoad, static_cast<float>(engine_.sceneB() + 1));
    outMaskMirror_.store(engine_.outMask(), std::memory_order_relaxed);

    uint32_t internal = engine_.takeInternalMacroMask();
    while (internal != 0) {
        const int i = lowestBit(internal);
        queueParamNotify(i, engine_.macroValue(i));
    }
}

void BimbierasPlugin::syncParamMirror(int idx, float v)
{
    if (paramMirror_[idx].load(std::memory_order_relaxed) != v) {
        paramMirror_[idx].store(v, std::memory_order_relaxed);
        queueParamNotify(idx, v);
    }
}

void BimbierasPlugin::queueParamNotify(int i, float v)
{
    notifyValue_[i].store(v, std::memory_order_relaxed);
    notifyMask_.fetch_or(1u << i, std::memory_order_acq_rel);
}

void BimbierasPlugin::flushHostNotifications()
{
    uint32_t mask = notifyMask_.exchange(0, std::memory_order_acq_rel);
    while (mask != 0) {
        const int i = lowestBit(mask);
        PlugHost->OnParamChanged(HostTag, i,
            floatToRaw(notifyValue_[i].load(std::memory_order_relaxed)));
    }
}

// --- voices (2b: note -> snapshot morph, last-note-wins; R5-Q2) ---

TVoiceHandle _stdcall BimbierasPlugin::TriggerVoice(PVoiceParams VoiceParams, intptr_t SetTag)
{
    TVoiceHandle handle = 0;
    for (int i = 0; i < kVoiceSlots; ++i)
        if (!voiceSlots_[i].test_and_set(std::memory_order_acquire)) {
            handle = static_cast<TVoiceHandle>(i + 1);
            break;
        }
    if (handle == 0)
        return 0;

    if (VoiceParams != nullptr) {
        // C5 = MIDI 60 at Pitch 0 (MiddleCFreq; empirical FL 2026 check pending).
        const int note = 60 + static_cast<int>(std::lround(VoiceParams->InitLevels.Pitch / 100.f));
        float vf = rawToFloat(PlugHost->Voice_ProcessEvent(SetTag, FPV_GetVelocity, 0, 0));
        if (!(vf >= 0.f && vf <= 1.f))
            vf = VolumeToVelocity(VoiceParams->InitLevels.Vol);
        int vel = static_cast<int>(std::lround(vf * 127.f));
        vel = vel < 1 ? 1 : (vel > 127 ? 127 : vel);
        BIM_LOG("TriggerVoice handle=%d note=%d vel=%d\n", (int)handle, note, vel);
        lastNote_.store(note, std::memory_order_relaxed);
        lastVel_.store(vel, std::memory_order_relaxed);
        voiceNote_[handle - 1].store(note, std::memory_order_relaxed);
        engine_.triggerNote(note, vel);
    } else {
        BIM_LOG("TriggerVoice handle=%d (no VoiceParams)\n", (int)handle);
        voiceNote_[handle - 1].store(-1, std::memory_order_relaxed);
    }
    return handle;
}

// Note-off feeds the engine's note stack (D4): releasing the newest held note
// retriggers the previous one, releasing the last one holds the position.
void _stdcall BimbierasPlugin::Voice_Release(TVoiceHandle Handle)
{
    BIM_LOG("Voice_Release handle=%d\n", (int)Handle);
    if (Handle >= 1 && Handle <= kVoiceSlots) {
        voiceSlots_[Handle - 1].clear(std::memory_order_release);
        engine_.releaseNote(voiceNote_[Handle - 1].load(std::memory_order_relaxed));
    }
}

void _stdcall BimbierasPlugin::Voice_Kill(TVoiceHandle Handle)
{
    BIM_LOG("Voice_Kill handle=%d\n", (int)Handle);
    if (Handle >= 1 && Handle <= kVoiceSlots) {
        voiceSlots_[Handle - 1].clear(std::memory_order_release);
        engine_.releaseNote(voiceNote_[Handle - 1].load(std::memory_order_relaxed));
    }
}

// --- UI API (GUI thread) ---

void BimbierasPlugin::uiSetMacro(int i, float v)
{
    v = clamp01(v);
    engine_.setMacroInput(i, v);
    PlugHost->OnParamChanged(HostTag, i, floatToRaw(v));
}

void BimbierasPlugin::uiSetFader(float v)
{
    v = clamp01(v);
    engine_.setFaderInput(v);
    PlugHost->OnParamChanged(HostTag, ParamABFader, floatToRaw(v));
}

void BimbierasPlugin::uiSetMorphXY(float x, float y)
{
    x = clamp01(x);
    y = clamp01(y);
    engine_.setMorphXInput(x);
    engine_.setMorphYInput(y);
    paramMirror_[ParamMorphX].store(x, std::memory_order_relaxed);
    paramMirror_[ParamMorphY].store(y, std::memory_order_relaxed);
    PlugHost->OnParamChanged(HostTag, ParamMorphX, floatToRaw(x));
    PlugHost->OnParamChanged(HostTag, ParamMorphY, floatToRaw(y));
}

bool BimbierasPlugin::uiCommand(const Command& c)
{
    BIM_LOG("uiCommand type=%d a=%d b=%d out=%d curve=%d x=%.4f y=%.4f ptCount=%d\n",
            static_cast<int>(c.type), c.a, c.b, c.out, c.curve,
            static_cast<double>(c.x), static_cast<double>(c.y), c.ptCount);
    if (!engine_.pushCommand(c))
        return false;
    PlugHost->Dispatcher(HostTag, FHD_SetDirty, 0, 0);
    switch (c.type) {
        case CmdType::AddOut:
            PlugHost->Dispatcher(HostTag, FHD_NamesChanged, 0, FPN_OutCtrl);
            break;
        case CmdType::RemoveOut:
            PlugHost->Dispatcher(HostTag, FHD_KillIntCtrl, c.a, c.a);
            PlugHost->Dispatcher(HostTag, FHD_NamesChanged, 0, FPN_OutCtrl);
            break;
        case CmdType::SetOutCount: {
            // Kill FL links/automation on slots that shrink away. The mirror
            // lags the command ring by a tick at most; good enough for kills.
            const int n = c.a < 0 ? 0 : (c.a > kMaxOuts ? kMaxOuts : c.a);
            const uint64_t removed = outMaskMirror_.load(std::memory_order_relaxed)
                                     & ~lowMask<uint64_t>(n);
            for (int i = 0; i < kMaxOuts; ++i)
                if (removed & (1ull << i))
                    PlugHost->Dispatcher(HostTag, FHD_KillIntCtrl, i, i);
            PlugHost->Dispatcher(HostTag, FHD_NamesChanged, 0, FPN_OutCtrl);
            break;
        }
        default:
            break;
    }
    return true;
}

void BimbierasPlugin::uiShowParamMenu(int paramIndex)
{
    if (paramIndex >= 0 && paramIndex < kNumParams)
        PlugHost->Dispatcher(HostTag, FHD_ShowStandardParamMenu, paramIndex, 0);
}

void BimbierasPlugin::uiEditorResized()
{
    PlugHost->Dispatcher(HostTag, FHD_EditorResized, 0, 0);
}

void BimbierasPlugin::uiSetSettings(const Settings& st)
{
    Command c;
    c.type = CmdType::SetSettings;
    c.settings = st;
    uiCommand(c);
}

} // namespace bimbieras

// --- DLL entry / export ---

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID)
{
    if (fdwReason == DLL_PROCESS_ATTACH)
        bimbieras::gDLLInstance = hinstDLL;
    return TRUE;
}

extern "C" __declspec(dllexport) TFruityPlug* _stdcall
CreatePlugInstance(TFruityPlugHost* Host, int Tag)
{
    return new bimbieras::BimbierasPlugin(Tag, Host);
}
