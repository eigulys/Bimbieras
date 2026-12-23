// Dev-only offscreen UI preview: renders the editor to PNGs without FL Studio.
// A stub TFruityPlugHost satisfies the SDK constructor; NewTick() is driven
// manually so the seqlock mirror feeds the panels. Not part of the plugin.
#include "Bridge/BimbierasPlugin.h"
#include "UI/CurveEditor.h"
#include "UI/PluginEditor.h"
#include "UI/ValueBox.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <cmath>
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

// ---------------------------------------------------------------------------
// #5/R13 gesture check: drives CurveEditor's real mouse handlers offscreen, so
// endpoint dragging and the boundary strip are exercised by code and not only by
// the data-path tests in BimbierasTests (which cannot link juce_gui_basics).
// Every gesture is asserted against the engine-side curve it produced; the
// failure count feeds the process exit code.
// ---------------------------------------------------------------------------
static int gGestureFails = 0;

static CurveEditor* findCurveEditor(juce::Component& root)
{
    for (int i = 0; i < root.getNumChildComponents(); ++i) {
        auto* c = root.getChildComponent(i);
        if (c == nullptr)
            continue;
        if (auto* ce = dynamic_cast<CurveEditor*>(c))
            return ce;
        if (auto* nested = findCurveEditor(*c))
            return nested;
    }
    return nullptr;
}

// Exact compare: endpoint X is welded, not approximated, and the grid steps used
// here (0, 1/2, 1, 1/32) are all representable.
static void checkCurve(const char* what, BimbierasPlugin& plugin, int pc, const CurvePoint* want)
{
    for (int i = 0; i < 3; ++i)
        plugin.NewTick();
    State s;
    float outs[kMaxOuts];
    bool ok = plugin.uiReadState(s, outs);
    const Assignment* a = ok ? &s.assigns[0][0] : nullptr;
    if (a != nullptr) {
        ok = (a->pointCount == pc);
        for (int i = 0; ok && i < pc; ++i)
            ok = (a->points[i].x == want[i].x) && (a->points[i].y == want[i].y);
    }
    std::printf("%-34s %s  pc=%d", what, ok ? "ok" : "FAIL", a ? a->pointCount : -1);
    if (a != nullptr)
        for (int i = 0; i < a->pointCount; ++i)
            std::printf(" {%7.4f,%7.4f}", static_cast<double>(a->points[i].x),
                        static_cast<double>(a->points[i].y));
    std::printf("\n");
    if (!ok)
        ++gGestureFails;
}

static void probeCurveGestures(BimbierasPlugin& plugin, PluginEditor& editor)
{
    Command c;
    c.type = CmdType::SetCurvePoints;
    c.a = 0;
    c.b = 0;
    c.ptCount = 2;
    c.pts[0] = { 0.f, 0.f };
    c.pts[1] = { 1.f, 1.f };
    plugin.uiCommand(c);
    for (int i = 0; i < 3; ++i)
        plugin.NewTick();   // the editor reads the mirror, so the reset must land first

    editor.setSize(760, 760);
    juce::MessageManager::getInstance()->runDispatchLoopUntil(120);
    editor.showCurveEditorForPreview(0, 0);
    juce::MessageManager::getInstance()->runDispatchLoopUntil(120);

    CurveEditor* ce = findCurveEditor(editor);
    if (ce == nullptr) {
        std::printf("FAIL CurveEditor not found in the tree\n");
        ++gGestureFails;
        return;
    }

    juce::MouseInputSource src = juce::Desktop::getInstance().getMainMouseSource();
    const juce::Time t;
    auto send = [&](void (juce::MouseListener::*m)(const juce::MouseEvent&), float x, float y,
                    int clicks, bool dragged) {
        const juce::Point<float> p(x, y);
        const juce::MouseEvent e(src, p, juce::ModifierKeys::leftButtonModifier, 1.f, 0.f, 0.f,
                                 0.f, 0.f, ce, ce, t, p, t, clicks, dragged);
        (ce->*m)(e);
    };
    auto gesture = [&](float grabX, float grabY, float endX, float endY) {
        send(&juce::MouseListener::mouseDown, grabX, grabY, 1, false);
        for (int i = 1; i <= 10; ++i)
            send(&juce::MouseListener::mouseDrag,
                 grabX + (endX - grabX) * (static_cast<float>(i) / 10.f),
                 grabY + (endY - grabY) * (static_cast<float>(i) / 10.f), 1, true);
        send(&juce::MouseListener::mouseUp, endX, endY, 1, true);
    };

    // plot_ at 760x760 = (10, 30, 740, 670): walls x=10 / x=750, floor y=700,
    // ceiling y=30. The markers sit exactly on those edges.
    const CurvePoint wTop[]     = { { 0.f, 1.f }, { 1.f, 1.f } };
    const CurvePoint inverted[] = { { 0.f, 1.f }, { 1.f, 0.f } };
    const CurvePoint wBottom[]  = { { 0.f, 0.f }, { 1.f, 0.f } };
    const CurvePoint upright[]  = { { 0.f, 0.f }, { 1.f, 1.f } };
    const CurvePoint added[]    = { { 0.f, 0.f }, { 0.5f, 0.5f }, { 1.f, 1.f } };
    const CurvePoint clamped[]  = { { 0.f, 0.f }, { kCurveBoundaryGap, 0.5f }, { 1.f, 1.f } };
    const CurvePoint deleted[]  = { { 0.f, 0.f }, { 1.f, 1.f } };

    // 1) both endpoint squares grab ON the boundary edge (the old contains() bug)
    gesture(10.f, 700.f, 10.f, 30.f);
    checkCurve("left square on the floor -> top", plugin, 2, wTop);
    gesture(750.f, 30.f, 750.f, 700.f);
    checkCurve("right square on the wall -> floor", plugin, 2, inverted);

    // 2) R13: the boundary strip grabs the nearest endpoint instead of doing
    //    nothing, so the wall itself inverts the range without any marker hunt
    gesture(14.f, 350.f, 14.f, 700.f);
    checkCurve("left strip -> floor", plugin, 2, wBottom);
    gesture(746.f, 350.f, 746.f, 30.f);
    checkCurve("right strip -> ceiling", plugin, 2, upright);

    // 3) interior points still add mid-plot and stop one grid step off the wall
    gesture(380.f, 365.f, 380.f, 365.f);
    checkCurve("click mid-plot adds", plugin, 3, added);
    gesture(380.f, 365.f, 4.f, 365.f);
    checkCurve("interior dragged to the wall", plugin, 3, clamped);

    // 4) double-click removes it again (no endpoint bonus there)
    send(&juce::MouseListener::mouseDoubleClick, 33.f, 365.f, 2, false);
    checkCurve("double-click deletes interior", plugin, 2, deleted);
}

// Push a settings change and let the engine apply it so the mirror feeds panels.
static void applySettings(BimbierasPlugin& plugin, const Settings& st)
{
    plugin.uiSetSettings(st);
    for (int i = 0; i < 4; ++i)
        plugin.NewTick();
}

// ---------------------------------------------------------------------------
// #4 auto-scale check: the MorphPanel strip shows 0-100 while the engine keeps
// physical units (speed u/s, inertia -1..1, spin deg/s). Verifies the displayed
// mapping and that dragging a box writes the mapped physical values back into
// the engine. ValueBox mouse handlers are driven directly, like the curve
// gestures; the failure count feeds the process exit code.
// ---------------------------------------------------------------------------
static void collectValueBoxes(juce::Component& root, juce::Array<ValueBox*>& out)
{
    for (int i = 0; i < root.getNumChildComponents(); ++i) {
        auto* c = root.getChildComponent(i);
        if (c == nullptr)
            continue;
        if (auto* vb = dynamic_cast<ValueBox*>(c))
            out.add(vb);
        collectValueBoxes(*c, out);
    }
}

static void checkAuto(const char* what, BimbierasPlugin& plugin,
                      float speed, float inertia, float spin)
{
    for (int i = 0; i < 3; ++i)
        plugin.NewTick();
    State s;
    float outs[kMaxOuts];
    bool ok = plugin.uiReadState(s, outs);
    if (ok) {
        ok = std::fabs(s.settings.autoSpeed - speed) < 0.005f
             && std::fabs(s.settings.autoInertia - inertia) < 0.005f
             && std::fabs(s.settings.autoSpin - spin) < 0.5f;
    }
    std::printf("%-34s %s  speed=%.4f inertia=%.3f spin=%.2f\n", what,
                ok ? "ok" : "FAIL",
                static_cast<double>(s.settings.autoSpeed),
                static_cast<double>(s.settings.autoInertia),
                static_cast<double>(s.settings.autoSpin));
    if (!ok)
        ++gGestureFails;
}

static void probeAutoScale(BimbierasPlugin& plugin, PluginEditor& editor)
{
    // MorphPanel is added to content_ before NotesPanel, so the first three
    // ValueBoxes in tree order are Speed / Inertia / Spin (the NotesPanel
    // Time/Min/Max boxes follow).
    juce::Array<ValueBox*> boxes;
    collectValueBoxes(editor, boxes);
    if (boxes.size() != 6) {
        std::printf("FAIL expected 6 ValueBoxes, found %d\n", boxes.size());
        ++gGestureFails;
        return;
    }
    ValueBox* speed = boxes[0];
    ValueBox* inertia = boxes[1];
    ValueBox* spin = boxes[2];

    // Engine holds speed 0.4 / inertia 0.6 / spin 25 (set in main): the strip
    // must display the mapped 0-100 values (56 / 60 / 28).
    const double wantSpeedUi = std::round(100.0 * std::log(0.4 / 0.05) / std::log(40.0));
    const double wantInertiaUi = 60.0;
    const double wantSpinUi = std::round(100.0 * std::log(1.0 + (25.0 / 360.0) * (std::exp(3.0) - 1.0)) / 3.0);
    const bool shown = speed->getValue() == wantSpeedUi
                       && inertia->getValue() == wantInertiaUi
                       && spin->getValue() == wantSpinUi;
    std::printf("%-34s %s  shown %.0f/%.0f/%.0f\n", "auto strip shows 0-100 scale",
                shown ? "ok" : "FAIL", speed->getValue(), inertia->getValue(), spin->getValue());
    if (!shown)
        ++gGestureFails;

    juce::MouseInputSource src = juce::Desktop::getInstance().getMainMouseSource();
    const juce::Time t;
    auto drag = [&](ValueBox* box, float dy) {
        const juce::Point<float> p(5.f, 10.f);
        auto ev = [&](float y, bool dragged) {
            return juce::MouseEvent(src, juce::Point<float>(5.f, y),
                                    juce::ModifierKeys::leftButtonModifier, 1.f, 0.f, 0.f,
                                    0.f, 0.f, box, box, t, p, t, 1, dragged);
        };
        box->mouseDown(ev(10.f, false));
        box->mouseDrag(ev(10.f + dy, true));
        box->mouseUp(ev(10.f + dy, true));
    };

    // Sensitivity 0.5 units/px: spin +40 px up = +20 -> ui 48 -> ~60.75 deg/s.
    // sendSettings reads all three boxes, so speed quantizes to ui 56 (~0.3946).
    drag(spin, -40.f);
    const float spin48 = static_cast<float>(360.0 * (std::exp(3.0 * 48.0 / 100.0) - 1.0) / (std::exp(3.0) - 1.0));
    const float speed56 = static_cast<float>(0.05 * std::pow(40.0, 56.0 / 100.0));
    checkAuto("spin drag up -> deg/s", plugin, speed56, 0.6f, spin48);

    // Speed 20 px down = -10 -> ui 46 -> ~0.2729 u/s.
    drag(speed, 20.f);
    const float speed46 = static_cast<float>(0.05 * std::pow(40.0, 46.0 / 100.0));
    checkAuto("speed drag down -> u/s", plugin, speed46, 0.6f, spin48);

    // Inertia 60 px down = -30 -> ui 30 -> 0.3.
    drag(inertia, 60.f);
    checkAuto("inertia drag down -> swing", plugin, speed46, 0.3f, spin48);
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
        // #4: the auto strip now shows the 0-100 scale - new filename so the
        // media cache cannot serve the old physical-unit strip.
        shot(editor, 760, 760, root.getChildFile("User/ui-check-r14-4-auto-760.png"));
        probeAutoScale(plugin, editor);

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
        probeCurveGestures(plugin, editor);
        if (gGestureFails != 0)
            std::printf("gesture checks FAILED: %d\n", gGestureFails);
        else
            std::printf("gesture checks: all ok\n");
    }
    juce::shutdownJuce_GUI();
    return gGestureFails == 0 ? 0 : 1;
}
