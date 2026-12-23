// Dev-only offscreen UI preview: renders the editor to PNGs without FL Studio.
// A stub TFruityPlugHost satisfies the SDK constructor; NewTick() is driven
// manually so the seqlock mirror feeds the panels. Not part of the plugin.
#include "Bridge/BimbierasPlugin.h"
#include "UI/PluginEditor.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <cstdio>

using namespace bimbieras;

struct StubHost : TFruityPlugHost {
    intptr_t _stdcall Dispatcher(TPluginTag, intptr_t ID, intptr_t, intptr_t) override
    {
        if (ID == FHD_GetPath) {
            static char path[] = "C:\\BimbierasPreview";
            return reinterpret_cast<intptr_t>(path);
        }
        return 0;
    }
    void _stdcall OnParamChanged(TPluginTag, int, int) override {}
    void _stdcall OnHint(TPluginTag, char*) override {}
    void _stdcall ComputeLRVol_Old(float&, float&, int, float) override {}
    void _stdcall Voice_Release(intptr_t) override {}
    void _stdcall Voice_Kill(intptr_t, BOOL) override {}
    int _stdcall Voice_ProcessEvent(intptr_t, intptr_t, intptr_t, intptr_t) override { return 0; }
    void _stdcall LockMix_Old() override {}
    void _stdcall UnlockMix_Old() override {}
    void _stdcall MIDIOut_Delayed(TPluginTag, intptr_t) override {}
    void _stdcall MIDIOut(TPluginTag, intptr_t) override {}
    void _stdcall AddWave_32FM_32FS_Ramp(void*, void*, int, float, float, float&, float&) override {}
    void _stdcall AddWave_32FS_32FS_Ramp(void*, void*, int, float, float, float&, float&) override {}
    bool _stdcall LoadSample(TSampleHandle&, char*, PWaveFormatExtensible, int) override { return false; }
    void* _stdcall GetSampleData(TSampleHandle, int&) override { return nullptr; }
    void _stdcall CloseSample(TSampleHandle) override {}
    int _stdcall GetSongMixingTime() override { return 0; }
    double _stdcall GetSongMixingTime_A() override { return 0.0; }
    double _stdcall GetSongPlayingTime() override { return 0.0; }
    void _stdcall OnControllerChanged(TPluginTag, intptr_t, intptr_t) override {}
    void* _stdcall GetSendBuffer(intptr_t) override { return nullptr; }
    void _stdcall PlugMsg_Delayed(TPluginTag, intptr_t) override {}
    void _stdcall PlugMsg_Kill(TPluginTag, intptr_t) override {}
    void _stdcall GetSampleInfo(TSampleHandle, PSampleInfo) override {}
    void _stdcall DistWave_32FM(int, int, void*, int, float, float, float) override {}
    void* _stdcall GetMixBuffer(int) override { return nullptr; }
    void* _stdcall GetInsBuffer(TPluginTag, int) override { return nullptr; }
    BOOL _stdcall PromptEdit(int, int, char*, char*, int&) override { return 0; }
    void _stdcall SuspendOutput_Old() override {}
    void _stdcall ResumeOutput_Old() override {}
    void _stdcall GetSampleRegion(TSampleHandle, int, PSampleRegion) override {}
    void _stdcall ComputeLRVol(float&, float&, float, float) override {}
    void _stdcall LockPlugin(TPluginTag) override {}
    void _stdcall UnlockPlugin(TPluginTag) override {}
    void _stdcall LockMix_Shared_Old() override {}
    void _stdcall UnlockMix_Shared_Old() override {}
    void _stdcall GetInBuffer(TPluginTag, intptr_t, PIOBuffer) override {}
    void _stdcall GetOutBuffer(TPluginTag, intptr_t, PIOBuffer) override {}
    TOutVoiceHandle _stdcall TriggerOutputVoice(TVoiceParams*, intptr_t, intptr_t) override { return 0; }
    void _stdcall OutputVoice_Release(TOutVoiceHandle) override {}
    void _stdcall OutputVoice_Kill(TOutVoiceHandle) override {}
    int _stdcall OutputVoice_ProcessEvent(TOutVoiceHandle, intptr_t, intptr_t, intptr_t) override { return 0; }
    BOOL _stdcall PromptEdit_Ex(int, int, const char*, char*, int&, int&, int&, int, int) override { return 0; }
    void _stdcall SuspendOutput(TPluginTag) override {}
    void _stdcall ResumeOutput(TPluginTag) override {}
};

static void populate(BimbierasPlugin& plugin)
{
    // Fader first: applyFader overwrites macros (last-writer-wins), so the
    // macro positions must be written after it to stay visible.
    plugin.uiSetFader(0.759f);
    plugin.NewTick();
    plugin.uiSetMacro(0, 0.30f);
    plugin.uiSetMacro(1, 0.65f);
    plugin.uiSetMacro(2, 0.10f);
    plugin.uiSetMacro(3, 0.85f);
    for (int m = 0; m < 4; ++m) {
        Command mac;
        mac.type = CmdType::SetMacroActive;
        mac.a = m;
        mac.x = 1.f;
        plugin.uiCommand(mac);
    }
    // Rows are pre-bound to A1..A12 (D2); switch a few LEDs on for the shot.
    for (int k = 0; k < 4; ++k) {
        Command c;
        c.type = CmdType::SetAssignActive;
        c.a = 0;
        c.b = k;
        c.x = 1.f;
        plugin.uiCommand(c);
    }
    for (int i = 0; i < 8; ++i)
        plugin.NewTick();
}

// The curve editor is an overlay inside the editor; drive a shape with free
// endpoint Y (D7) and open it so the preset row gets into a shot.
static void driveCurve(BimbierasPlugin& plugin)
{
    Command c;
    c.type = CmdType::SetCurvePoints;
    c.a = 0;
    c.b = 0;
    c.ptCount = 4;
    c.pts[0] = { 0.f, 1.f };
    c.pts[1] = { 0.33f, 0.12f };
    c.pts[2] = { 0.66f, 0.88f };
    c.pts[3] = { 1.f, 0.f };
    plugin.uiCommand(c);
    plugin.NewTick();
}

// #5: a breakpoint pushed onto the boundary must come back held one visible
// segment away from it, with the endpoint squares welded to exactly 0 / 1 -
// proof that the editor can no longer show a "fake endpoint" sliver.
static void driveBoundaryCurve(BimbierasPlugin& plugin)
{
    Command c;
    c.type = CmdType::SetCurvePoints;
    c.a = 0;
    c.b = 0;
    c.ptCount = 3;
    c.pts[0] = { 0.f,     1.f };
    c.pts[1] = { 0.9995f, 0.15f };
    c.pts[2] = { 1.f,     0.f };
    plugin.uiCommand(c);
    plugin.NewTick();
}

// Push a settings change and let the engine apply it so the mirror feeds panels.
static void applySettings(BimbierasPlugin& plugin, const Settings& st)
{
    plugin.uiSetSettings(st);
    for (int i = 0; i < 4; ++i)
        plugin.NewTick();
}

static void shot(PluginEditor& editor, int w, int h, const juce::File& file)
{
    editor.setSize(w, h);
    juce::MessageManager::getInstance()->runDispatchLoopUntil(150);
    const auto img = editor.createComponentSnapshot(editor.getLocalBounds(), false);
    juce::FileOutputStream out(file);
    if (out.openedOk()) {
        juce::PNGImageFormat png;
        png.writeImageToStream(img, out);
        std::printf("wrote %s (%dx%d)\n", file.getFullPathName().toRawUTF8(),
                    img.getWidth(), img.getHeight());
    } else {
        std::printf("FAILED to open %s\n", file.getFullPathName().toRawUTF8());
    }
}

int main()
{
    juce::initialiseJuce_GUI();
    {
        StubHost host;
        BimbierasPlugin plugin(1, &host);
        populate(plugin);
        PluginEditor editor(plugin);
        // exe lives in <root>/build -> project root is its grandparent.
        const juce::File root = juce::File::getSpecialLocation(juce::File::currentExecutableFile)
                                    .getParentDirectory().getParentDirectory();
        // E5: base 760x760, uniform scale-up, and an off-aspect host size that
        // must snap to the content ratio (keeping the height, R12-Q4) instead of
        // letterboxing: 900x500 -> 700x700 (700 is the minimum width).
        shot(editor, 760, 760, root.getChildFile("User/ui-check-r9-final-760.png"));
        shot(editor, 1140, 1140, root.getChildFile("User/ui-check-r9-final-1140.png"));
        shot(editor, 900, 500, root.getChildFile("User/ui-check-r9-e5-snap-900x500.png"));

        // E4 panels: turn on the autonomous cursor so the MorphPanel auto strip
        // (lamp + Speed/Inertia/Spin ValueBoxes) is populated in the shot.
        {
            State s; float outs[kMaxOuts];
            if (plugin.uiReadState(s, outs)) {
                s.settings.autoMorphOn = true;
                s.settings.autoSpeed = 0.4f;
                s.settings.autoInertia = 0.6f;
                s.settings.autoSpin = 25.f;
                applySettings(plugin, s.settings);
            }
        }
        shot(editor, 760, 760, root.getChildFile("User/ui-check-r9-e5-panels-760.png"));

        // Matrix view: the morph cursor must be hidden (D5).
        {
            State s; float outs[kMaxOuts];
            if (plugin.uiReadState(s, outs)) {
                s.settings.morphView = 1;
                applySettings(plugin, s.settings);
            }
        }
        shot(editor, 760, 760, root.getChildFile("User/ui-check-r9-e5-panels-matrix-760.png"));

        // Back to Free for the curve-overlay shots.
        {
            State s; float outs[kMaxOuts];
            if (plugin.uiReadState(s, outs)) {
                s.settings.morphView = 0;
                applySettings(plugin, s.settings);
            }
        }
        driveCurve(plugin);
        editor.showCurveEditorForPreview(0, 0);
        shot(editor, 760, 760, root.getChildFile("User/ui-check-r9-e5-curve-760.png"));
        editor.showCurveEditorForPreview(0, 0, true);
        shot(editor, 760, 760, root.getChildFile("User/ui-check-r9-e5-curve-save-760.png"));
        driveBoundaryCurve(plugin);
        editor.showCurveEditorForPreview(0, 0);
        shot(editor, 760, 760, root.getChildFile("User/ui-check-r13-5-boundary-760.png"));
    }
    juce::shutdownJuce_GUI();
    return 0;
}
