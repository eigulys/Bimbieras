// Bimbieras engine unit tests — no FL Studio, no GUI (Q17).
#include "Engine/Engine.h"
#include "Engine/Curve.h"
#include "State/Persistence.h"

#include <cmath>
#include <cstdio>

using namespace bimbieras;

static int g_checks = 0, g_failures = 0;

#define CHECK(cond)                                                        \
    do {                                                                   \
        ++g_checks;                                                        \
        if (!(cond)) {                                                     \
            ++g_failures;                                                  \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);    \
        }                                                                  \
    } while (0)

static bool approx(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) <= eps; }

static Command cmd(CmdType t) { Command c; c.type = t; return c; }

static void setSmoothing(Engine& e, float ms)
{
    Command c = cmd(CmdType::SetSettings);
    c.settings.smoothingMs = ms;
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
}

static void testDefaultState()
{
    Engine e;
    e.init(makeDefaultState());
    State s; float outs[kMaxOuts];
    CHECK(e.readMirror(s, outs));
    CHECK(activeCount(s.macroActive) == kInitialMacros);
    CHECK(activeCount(s.snapshotActive) == kInitialSnapshots);
    CHECK(activeCount(s.outActive) == kInitialOuts);
    for (int i = 0; i < kInitialMacros; ++i) {
        CHECK(s.assignCount[i] == 1);
        CHECK(s.assigns[i][0].out == i);          // Macro i -> Out i+1
        CHECK(s.outActive & (1ull << i));
    }
    CHECK(s.outActive == lowMask<uint64_t>(kInitialOuts));   // sequential prefix
    // initial snapshots identical (R3-Q5)
    for (int i = 1; i < kInitialSnapshots; ++i)
        for (int m = 0; m < kMaxMacros; ++m)
            CHECK(s.snapshots[i].values[m] == s.snapshots[0].values[m]);
}

static void testMappingSumClamp()
{
    Engine e;
    e.init(makeDefaultState());
    setSmoothing(e, 0.f);

    // macro 0 -> out 0 max 0.5; macro 1 -> out 0 max 0.5: sum = 1.0
    Command c = cmd(CmdType::SetAssignment);
    c.a = 0; c.b = 0; c.out = 0; c.x = 0.f; c.y = 0.5f; c.curve = CurveLinear;
    CHECK(e.pushCommand(c));
    c = cmd(CmdType::SetAssignment);
    c.a = 1; c.b = 0; c.out = 0; c.x = 0.f; c.y = 0.5f; c.curve = CurveLinear;
    CHECK(e.pushCommand(c));
    e.setMacroInput(0, 1.f);
    e.setMacroInput(1, 1.f);
    e.tick(0.001f);
    State s; float outs[kMaxOuts];
    e.readMirror(s, outs);
    CHECK(approx(outs[0], 1.0f));   // 0.5 + 0.5

    // both full range -> 2.0 clamped to 1.0
    c = cmd(CmdType::SetAssignment);
    c.a = 0; c.b = 0; c.out = 0; c.x = 0.f; c.y = 1.f; c.curve = CurveLinear;
    CHECK(e.pushCommand(c));
    c = cmd(CmdType::SetAssignment);
    c.a = 1; c.b = 0; c.out = 0; c.x = 0.f; c.y = 1.f; c.curve = CurveLinear;
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(approx(outs[0], 1.0f));
}

static void testInvertedRange()
{
    Engine e;
    e.init(makeDefaultState());
    setSmoothing(e, 0.f);
    Command c = cmd(CmdType::SetAssignment);
    c.a = 0; c.b = 0; c.out = 0; c.x = 1.f; c.y = 0.f; c.curve = CurveLinear;
    CHECK(e.pushCommand(c));
    e.setMacroInput(0, 0.25f);
    e.tick(0.001f);
    State s; float outs[kMaxOuts];
    e.readMirror(s, outs);
    CHECK(approx(outs[0], 0.75f));
}

static void testCurves()
{
    CHECK(approx(applyCurve(CurveLinear, 0.5f), 0.5f));
    CHECK(approx(applyCurve(CurveExp, 0.5f), 0.25f));
    CHECK(approx(applyCurve(CurveLog, 0.5f), std::sqrt(0.5f)));
    CHECK(approx(applyCurve(CurveSCurve, 0.5f), 0.5f));
    CHECK(approx(applyCurve(CurveSCurve, 0.f), 0.f));
    CHECK(approx(applyCurve(CurveSCurve, 1.f), 1.f));
    CHECK(approx(applyCurve(CurveLinear, -1.f), 0.f));
    CHECK(approx(applyCurve(CurveLinear, 2.f), 1.f));

    // breakpoint curves (2d)
    CurvePoint pts[3] = { {0.f, 0.f}, {0.5f, 0.75f}, {1.f, 1.f} };
    CHECK(approx(applyCurvePoints(pts, 3, 0.25f), 0.375f));
    CHECK(approx(applyCurvePoints(pts, 3, 0.5f), 0.75f));
    CHECK(approx(applyCurvePoints(pts, 3, 0.75f), 0.875f));
    CHECK(approx(applyCurvePoints(pts, 3, 0.f), 0.f));
    CHECK(approx(applyCurvePoints(pts, 3, 1.f), 1.f));

    CurvePoint gen[kMaxCurvePoints];
    const int n = generatePresetPoints(CurveExp, gen, kMaxCurvePoints);
    CHECK(n >= 2);
    CHECK(approx(gen[0].x, 0.f) && approx(gen[0].y, 0.f));
    CHECK(approx(gen[n - 1].x, 1.f) && approx(gen[n - 1].y, 1.f));
    CHECK(approx(applyCurvePoints(gen, n, 0.5f), applyCurve(CurveExp, 0.5f), 0.02f));
}

static void testSnapshots()
{
    Engine e;
    e.init(makeDefaultState());
    setSmoothing(e, 0.f);

    e.setMacroInput(0, 0.8f);
    e.tick(0.001f);

    // "+" captures current macros
    CHECK(e.pushCommand(cmd(CmdType::AddSnapshot)));
    e.tick(0.001f);
    State s; float outs[kMaxOuts];
    e.readMirror(s, outs);
    CHECK(activeCount(s.snapshotActive) == kInitialSnapshots + 1);
    CHECK(approx(s.snapshots[4].values[0], 0.8f));

    // change macros, recall morphs back (smoothstep over MorphTime = 100 ms)
    e.setMacroInput(0, 0.1f);
    e.tick(0.001f);
    Command c = cmd(CmdType::RecallSnapshot);
    c.a = 4;
    CHECK(e.pushCommand(c));
    e.tick(0.05f);
    CHECK(e.macroValue(0) > 0.1f && e.macroValue(0) < 0.8f);   // gliding, not instant
    CHECK(e.takeInternalMacroMask() != 0);   // host must be notified
    e.tick(0.06f);                           // total > 100 ms -> settled
    CHECK(approx(e.macroValue(0), 0.8f));

    // capture overwrites
    e.setMacroInput(0, 0.3f);
    e.tick(0.001f);
    c = cmd(CmdType::CaptureSnapshot);
    c.a = 4;
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(approx(s.snapshots[4].values[0], 0.3f));
}

static void testFader()
{
    Engine e;
    State st = makeDefaultState();
    for (int m = 0; m < kMaxMacros; ++m)
        st.snapshots[1].values[m] = 1.f;   // B = all 1, A = all 0
    e.init(st);
    setSmoothing(e, 0.f);

    e.setFaderInput(0.5f);
    e.tick(0.001f);
    for (int m = 0; m < kInitialMacros; ++m)
        CHECK(approx(e.macroValue(m), 0.5f));
    e.setFaderInput(1.f);
    e.tick(0.001f);
    CHECK(approx(e.macroValue(0), 1.f));
    e.setFaderInput(0.f);
    e.tick(0.001f);
    CHECK(approx(e.macroValue(0), 0.f));
}

// 2a: scene load rule R2-Q6 — inactive scene (weight 0) = prepare only.
static void testScenes()
{
    Engine e;
    State st = makeDefaultState();
    for (int m = 0; m < kMaxMacros; ++m) {
        st.snapshots[1].values[m] = 1.f;
        st.snapshots[2].values[m] = 0.7f;
        st.snapshots[3].values[m] = 0.2f;
    }
    e.init(st);
    setSmoothing(e, 0.f);

    // fader 0: B inactive -> loading B must not touch macros
    e.setSceneInput(false, 2);
    e.tick(0.001f);
    CHECK(e.sceneB() == 2);
    CHECK(approx(e.macroValue(0), 0.f));

    // fader 1: A inactive -> loading A must not touch macros (B = slot 2 = 0.7)
    e.setFaderInput(1.f);
    e.tick(0.001f);
    CHECK(approx(e.macroValue(0), 0.7f));
    e.setSceneInput(true, 3);
    e.tick(0.001f);
    CHECK(e.sceneA() == 3);
    CHECK(approx(e.macroValue(0), 0.7f));

    // fader 0: loading active A jumps instantly
    e.setFaderInput(0.f);
    e.tick(0.001f);
    CHECK(approx(e.macroValue(0), 0.2f));

    // mid fader: both active, load changes sound proportionally
    e.setFaderInput(0.5f);
    e.tick(0.001f);
    CHECK(approx(e.macroValue(0), 0.45f));  // lerp(0.2, 0.7, 0.5)
    e.setSceneInput(false, 1);
    e.tick(0.001f);
    CHECK(approx(e.macroValue(0), 0.6f));   // lerp(0.2, 1.0, 0.5)

    // invalid slot ignored (>= kMaxSnapshots)
    e.setSceneInput(true, kMaxSnapshots);
    e.tick(0.001f);
    CHECK(e.sceneA() == 3);

    // SetFaderAB command with -1 = keep
    Command c = cmd(CmdType::SetFaderAB);
    c.a = -1; c.b = 2;
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    CHECK(e.sceneA() == 3);
    CHECK(e.sceneB() == 2);
}

// 2b: note-triggered morph, smoothstep, retrigger, velocity->time.
static void testNoteMorph()
{
    Engine e;
    State st = makeDefaultState();
    for (int m = 0; m < kMaxMacros; ++m)
        st.snapshots[2].values[m] = 1.f;
    e.init(st);
    setSmoothing(e, 0.f);

    // baseNote 60: note 62 -> slot 2; fixed MorphTime 100 ms
    e.triggerNote(62, 100);
    e.tick(0.05f);
    CHECK(approx(e.macroValue(0), 0.5f));   // smoothstep(0.5) = 0.5
    e.tick(0.05f);
    CHECK(approx(e.macroValue(0), 1.f));

    // retrigger mid-morph starts from current values (last-note-wins)
    e.triggerNote(60, 100);                 // slot 0 = all 0
    e.tick(0.05f);
    CHECK(approx(e.macroValue(0), 0.5f));
    e.tick(0.05f);
    CHECK(approx(e.macroValue(0), 0.f));

    // note for an inactive slot is ignored (R3-Q5)
    e.triggerNote(60 + kMaxSnapshots, 100);
    e.tick(0.001f);
    CHECK(approx(e.macroValue(0), 0.f));

    // out-of-range note ignored
    e.triggerNote(10, 100);
    e.tick(0.001f);
    CHECK(approx(e.macroValue(0), 0.f));

    // velocity mode: 10 ms @ vel 127
    Command c = cmd(CmdType::SetSettings);
    c.settings.velocityMode = true;
    c.settings.minTimeMs = 10.f;
    c.settings.maxTimeMs = 1000.f;
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    e.triggerNote(62, 127);
    e.tick(0.011f);
    CHECK(approx(e.macroValue(0), 1.f));

    // velocity 1 -> 1000 ms
    e.triggerNote(60, 1);
    e.tick(0.5f);
    CHECK(approx(e.macroValue(0), 0.5f));
    e.tick(0.5f);
    CHECK(approx(e.macroValue(0), 0.f));
}

// 2c: morph surface — barycentric inside, hull edge outside, 1/2-point cases.
static void testMorphSurface()
{
    Engine e;
    State st = makeDefaultState();
    st.snapshotActive = 0;
    for (int i = 0; i < 3; ++i) {
        st.snapshotActive |= 1u << i;
        for (int m = 0; m < kMaxMacros; ++m)
            st.snapshots[i].values[m] = 0.f;
    }
    st.snapshots[0].x = 0.f; st.snapshots[0].y = 0.f;
    st.snapshots[1].x = 1.f; st.snapshots[1].y = 0.f;
    st.snapshots[2].x = 0.f; st.snapshots[2].y = 1.f;
    for (int m = 0; m < kMaxMacros; ++m)
        st.snapshots[1].values[m] = 1.f;
    e.init(st);
    setSmoothing(e, 0.f);

    // inside triangle (0,0)-(1,0)-(0,1): weights (0.5, 0.25, 0.25)
    e.setMorphXInput(0.25f);
    e.setMorphYInput(0.25f);
    e.tick(0.001f);
    CHECK(approx(e.macroValue(0), 0.25f));

    // corner (1,1) is outside the hull -> nearest edge (1,0)-(0,1), t=0.5
    e.setMorphXInput(1.f);
    e.setMorphYInput(1.f);
    e.tick(0.001f);
    CHECK(approx(e.macroValue(0), 0.5f));

    // moving a node re-evaluates the parked cursor
    Command c = cmd(CmdType::SetSnapshotPos);
    c.a = 1; c.x = 1.f; c.y = 1.f;   // triangle now covers (1,1)
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    CHECK(approx(e.macroValue(0), 1.f));

    // two snapshots: projection onto the segment (0,0)-(1,0)
    c = cmd(CmdType::SetSnapshotPos);
    c.a = 1; c.x = 1.f; c.y = 0.f;
    CHECK(e.pushCommand(c));
    c = cmd(CmdType::RemoveSnapshot);
    c.a = 2;
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    e.setMorphXInput(0.3f);
    e.setMorphYInput(0.7f);
    e.tick(0.001f);
    CHECK(approx(e.macroValue(0), 0.3f));

    // one snapshot: constant
    c = cmd(CmdType::RemoveSnapshot);
    c.a = 1;
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    e.setMorphXInput(0.9f);
    e.setMorphYInput(0.9f);
    e.tick(0.001f);
    CHECK(approx(e.macroValue(0), 0.f));
}

// 2d: editable breakpoint curves through the engine.
static void testCurvePoints()
{
    Engine e;
    e.init(makeDefaultState());
    setSmoothing(e, 0.f);

    Command c = cmd(CmdType::SetCurvePoints);
    c.a = 0; c.b = 0;
    c.ptCount = 3;
    c.pts[0] = { 0.f, 0.f };
    c.pts[1] = { 0.5f, 0.75f };
    c.pts[2] = { 1.f, 1.f };
    CHECK(e.pushCommand(c));
    e.setMacroInput(0, 0.5f);
    e.tick(0.001f);
    State s; float outs[kMaxOuts];
    e.readMirror(s, outs);
    CHECK(approx(outs[0], 0.75f));
    CHECK(s.assigns[0][0].curve == CurveCustom);

    // unsorted interior points get sorted, endpoints enforced
    c = cmd(CmdType::SetCurvePoints);
    c.a = 0; c.b = 0;
    c.ptCount = 4;
    c.pts[0] = { 0.2f, 0.9f };   // bad endpoint -> forced to (0,0)
    c.pts[1] = { 0.7f, 0.2f };
    c.pts[2] = { 0.3f, 0.4f };
    c.pts[3] = { 0.9f, 0.1f };   // bad endpoint -> forced to (1,1)
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(s.assigns[0][0].pointCount == 4);
    CHECK(approx(s.assigns[0][0].points[0].x, 0.f));
    CHECK(approx(s.assigns[0][0].points[1].x, 0.3f));
    CHECK(approx(s.assigns[0][0].points[2].x, 0.7f));
    CHECK(approx(s.assigns[0][0].points[3].x, 1.f));

    // switching preset regenerates (drops points)
    c = cmd(CmdType::SetAssignment);
    c.a = 0; c.b = 0; c.out = 0; c.x = 0.f; c.y = 1.f; c.curve = CurveExp;
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(s.assigns[0][0].pointCount == 0);
    CHECK(approx(outs[0], 0.25f));   // exp(0.5)

    // min/max edits keep custom points
    c = cmd(CmdType::SetCurvePoints);
    c.a = 0; c.b = 0;
    c.ptCount = 2;
    c.pts[0] = { 0.f, 0.f };
    c.pts[1] = { 1.f, 1.f };
    CHECK(e.pushCommand(c));
    c = cmd(CmdType::SetAssignment);
    c.a = 0; c.b = 0; c.out = 0; c.x = 0.f; c.y = 0.5f; c.curve = CurveCustom;
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(s.assigns[0][0].pointCount == 2);
    CHECK(approx(outs[0], 0.25f));   // 0.5 * 0.5
}

// Deterministic morph surface: S0=(0,1) macro0=1, S1=(1,1) macro0=0,
// S2/S3 at the bottom corners with macro0=0. Out 0 follows macro 0 linearly.
static void setupSquareSurface(Engine& e)
{
    e.setMacroInput(0, 1.f);
    e.tick(0.001f);
    Command c = cmd(CmdType::CaptureSnapshot);
    c.a = 0;
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    e.setMacroInput(0, 0.f);
    e.tick(0.001f);
    c = cmd(CmdType::CaptureSnapshot);
    c.a = 1;
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    const float pos[4][2] = { { 0.f, 1.f }, { 1.f, 1.f }, { 0.f, 0.f }, { 1.f, 0.f } };
    for (int i = 0; i < 4; ++i) {
        Command p = cmd(CmdType::SetSnapshotPos);
        p.a = i;
        p.x = pos[i][0];
        p.y = pos[i][1];
        CHECK(e.pushCommand(p));
        e.tick(0.001f);
    }
}

static void testSmoothingAndStandby()
{
    Engine e;
    e.init(makeDefaultState());
    setupSquareSurface(e);
    setSmoothing(e, 0.f);
    e.setMorphXInput(1.f);
    e.setMorphYInput(1.f);
    e.tick(0.001f);
    State s; float outs[kMaxOuts];
    e.readMirror(s, outs);
    CHECK(approx(outs[0], 0.f));             // parked on S1

    setSmoothing(e, 10.f);
    e.setMorphXInput(0.f);
    e.setMorphYInput(1.f);
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(outs[0] > 0.f && outs[0] < 1.f);   // cursor gliding, not instant

    for (int i = 0; i < 500; ++i)
        e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(approx(outs[0], 1.f, 1e-3f));

    e.takeOutChangedMask();
    e.tick(0.001f);
    CHECK(e.takeOutChangedMask() == 0);      // converged: standby, nothing to send
}

static void testSmoothing3s()
{
    Engine e;
    e.init(makeDefaultState());
    setupSquareSurface(e);
    setSmoothing(e, 0.f);
    e.setMorphXInput(1.f);
    e.setMorphYInput(1.f);
    e.tick(0.001f);

    setSmoothing(e, 3000.f);
    e.setMorphXInput(0.f);
    e.setMorphYInput(1.f);
    e.tick(0.001f);
    State s; float outs[kMaxOuts];
    e.readMirror(s, outs);
    CHECK(outs[0] > 0.f && outs[0] < 0.01f);   // very slow glide

    for (int i = 0; i < 3000; ++i)
        e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(approx(outs[0], 1.f - std::exp(-1.f), 0.01f));   // one tau

    // clamp above 3000
    setSmoothing(e, 5000.f);
    e.readMirror(s, outs);
    CHECK(approx(s.settings.smoothingMs, 3000.f));
}

// Smoothing belongs to the X/Y cursor only: macro knobs, the A/B fader and
// snapshot recall stay real-time and take over from an running glide.
static void testRealtimeMacroFaderRecall()
{
    Engine e;
    e.init(makeDefaultState());
    setupSquareSurface(e);
    setSmoothing(e, 3000.f);
    e.setMorphXInput(0.f);
    e.setMorphYInput(1.f);
    e.tick(0.001f);
    State s; float outs[kMaxOuts];
    e.readMirror(s, outs);
    CHECK(outs[0] < 0.01f);                  // glide barely started

    e.setMacroInput(0, 0.75f);
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(approx(outs[0], 0.75f));           // macro jumps instantly
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(approx(outs[0], 0.75f));           // glide cancelled, value holds

    e.setFaderInput(0.5f);                   // A=S0(1), B=S1(0)
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(approx(outs[0], 0.5f));            // fader real-time too

    e.setMorphXInput(0.f);
    e.setMorphYInput(1.f);
    e.tick(0.001f);                          // glide running again
    Command r = cmd(CmdType::RecallSnapshot);
    r.a = 1;
    CHECK(e.pushCommand(r));
    for (int i = 0; i < 200; ++i)
        e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(approx(outs[0], 0.f));             // recall morph wins over the glide
}

static void testCapacities()
{
    Engine e;
    e.init(makeDefaultState());
    for (int i = 0; i < 20; ++i)
        e.pushCommand(cmd(CmdType::AddMacro));
    for (int i = 0; i < 60; ++i)
        e.pushCommand(cmd(CmdType::AddSnapshot));
    for (int i = 0; i < 80; ++i)
        e.pushCommand(cmd(CmdType::AddOut));
    e.tick(0.001f);
    State s; float outs[kMaxOuts];
    e.readMirror(s, outs);
    CHECK(activeCount(s.macroActive) == kMaxMacros);
    CHECK(activeCount(s.snapshotActive) == kMaxSnapshots);
    CHECK(activeCount(s.outActive) == kMaxOuts);
    CHECK(kMaxOuts == 60);
    CHECK(kMaxSnapshots == 25);

    // assignments cap at 12 for macro 0
    for (int i = 0; i < 20; ++i) {
        Command c = cmd(CmdType::AddAssignment);
        c.a = 0;
        e.pushCommand(c);
    }
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(s.assignCount[0] == kMaxAssignments);
}

static void testRemovalClears()
{
    Engine e;
    e.init(makeDefaultState());
    // macro 1 assignment -> out 0 (shared)
    Command c = cmd(CmdType::SetAssignment);
    c.a = 1; c.b = 0; c.out = 0; c.x = 0.f; c.y = 1.f; c.curve = CurveLinear;
    CHECK(e.pushCommand(c));
    e.tick(0.001f);

    c = cmd(CmdType::RemoveOut);
    c.a = 0;
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    State s; float outs[kMaxOuts];
    e.readMirror(s, outs);
    CHECK((s.outActive & 1ull) == 0);
    CHECK(s.assignCount[0] == 0);
    CHECK(s.assignCount[1] == 0);   // assignments targeting removed out cleared

    c = cmd(CmdType::RemoveMacro);
    c.a = 2;
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK((s.macroActive & (1u << 2)) == 0);
    CHECK(s.assignCount[2] == 0);
}

static void testOutReveal()
{
    Engine e;
    e.init(makeDefaultState());
    setSmoothing(e, 0.f);
    Command c = cmd(CmdType::AddOut);
    c.a = 7;   // reveal exact slot
    CHECK(e.pushCommand(c));
    c = cmd(CmdType::SetAssignment);
    c.a = 0; c.b = 0; c.out = 7; c.x = 0.f; c.y = 1.f; c.curve = CurveLinear;
    CHECK(e.pushCommand(c));
    e.setMacroInput(0, 0.7f);
    e.tick(0.001f);
    State s; float outs[kMaxOuts];
    e.readMirror(s, outs);
    CHECK(s.outActive & (1ull << 7));
    CHECK(approx(outs[7], 0.7f));
    CHECK(e.outSdkValue(7) == static_cast<intptr_t>(0.7f * kOutScale));
}

// High out slots (>= 32) exercise the 64-bit masks end to end.
static void testOut60()
{
    Engine e;
    e.init(makeDefaultState());
    setSmoothing(e, 0.f);
    Command c = cmd(CmdType::AddOut);
    c.a = 59;   // J6
    CHECK(e.pushCommand(c));
    c = cmd(CmdType::SetAssignment);
    c.a = 0; c.b = 0; c.out = 59; c.x = 0.f; c.y = 1.f; c.curve = CurveLinear;
    CHECK(e.pushCommand(c));
    e.setMacroInput(0, 0.7f);
    e.tick(0.001f);
    State s; float outs[kMaxOuts];
    e.readMirror(s, outs);
    CHECK(s.outActive & (1ull << 59));
    CHECK(approx(outs[59], 0.7f));
    CHECK(e.outSdkValue(59) == static_cast<intptr_t>(0.7f * kOutScale));
    CHECK((e.takeOutChangedMask() & (1ull << 59)) != 0);

    c = cmd(CmdType::RemoveOut);
    c.a = 59;
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK((s.outActive & (1ull << 59)) == 0);
    CHECK(s.assignCount[0] == 0);
}

static void testSerialization()
{
    Engine e;
    e.init(makeDefaultState());
    setSmoothing(e, 25.f);
    e.setMacroInput(0, 0.42f);
    e.pushCommand(cmd(CmdType::AddSnapshot));
    Command c = cmd(CmdType::SetAssignment);
    c.a = 0; c.b = 0; c.out = 2; c.x = 0.2f; c.y = 0.9f; c.curve = CurveSCurve;
    e.pushCommand(c);
    c = cmd(CmdType::AddOut);
    c.a = 59;
    e.pushCommand(c);
    c = cmd(CmdType::SetSnapshotPos);
    c.a = 0; c.x = 0.1f; c.y = 0.9f;
    e.pushCommand(c);
    c = cmd(CmdType::SetCurvePoints);
    c.a = 0; c.b = 0; c.ptCount = 3;
    c.pts[0] = { 0.f, 0.f };
    c.pts[1] = { 0.4f, 0.6f };
    c.pts[2] = { 1.f, 1.f };
    e.pushCommand(c);
    e.tick(0.001f);

    State s; float outs[kMaxOuts];
    CHECK(e.readMirror(s, outs));
    const auto tree = persistence::stateToTree(s);
    State loaded;
    CHECK(persistence::treeToState(tree, loaded));
    CHECK(loaded.macroActive == s.macroActive);
    CHECK(loaded.snapshotActive == s.snapshotActive);
    CHECK(loaded.outActive == s.outActive);
    CHECK(loaded.outActive & (1ull << 59));
    CHECK(approx(loaded.macros[0], s.macros[0]));
    CHECK(approx(loaded.settings.smoothingMs, 25.f));
    CHECK(loaded.assignCount[0] == s.assignCount[0]);
    CHECK(loaded.assigns[0][0].out == 2);
    CHECK(loaded.assigns[0][0].curve == CurveCustom);
    CHECK(loaded.assigns[0][0].pointCount == 3);
    CHECK(approx(loaded.assigns[0][0].points[1].x, 0.4f));
    CHECK(approx(loaded.assigns[0][0].points[1].y, 0.6f));
    CHECK(approx(loaded.assigns[0][0].min, 0.2f));
    CHECK(approx(loaded.assigns[0][0].max, 0.9f));
    CHECK(approx(loaded.snapshots[4].values[0], s.snapshots[4].values[0]));
    CHECK(approx(loaded.snapshots[0].x, 0.1f));
    CHECK(approx(loaded.snapshots[0].y, 0.9f));
    CHECK(loaded.settings.gridDivisions == 12);
    CHECK(loaded.settings.gridSnap == true);
    CHECK(approx(loaded.morphX, s.morphX));
    CHECK(approx(loaded.morphY, s.morphY));

    // unknown version refused, defaults kept
    auto bad = tree;
    bad.setProperty("version", 99, nullptr);
    State untouched = makeDefaultState();
    CHECK(!persistence::treeToState(bad, untouched));

    // v1 (MVP) state loads with defaults for the new fields
    juce::ValueTree v1("Bimbieras");
    v1.setProperty("version", 1, nullptr);
    juce::ValueTree macros("Macros");
    macros.setProperty("activeMask", 0xF, nullptr);
    v1.addChild(macros, -1, nullptr);
    juce::ValueTree outsV1("Outs");
    outsV1.setProperty("activeMask", 0xF, nullptr);   // int32 mask, v1 style
    v1.addChild(outsV1, -1, nullptr);
    juce::ValueTree snaps("Snapshots");
    snaps.setProperty("activeMask", 0xF, nullptr);
    juce::ValueTree s0("S");
    s0.setProperty("i", 0, nullptr);                // no x/y in v1 -> default placement
    snaps.addChild(s0, -1, nullptr);
    v1.addChild(snaps, -1, nullptr);
    juce::ValueTree settings("Settings");
    settings.setProperty("smoothingMs", 50.0, nullptr);
    v1.addChild(settings, -1, nullptr);
    State migrated;
    CHECK(persistence::treeToState(v1, migrated));
    CHECK(migrated.outActive == 0xFull);
    CHECK(approx(migrated.settings.smoothingMs, 50.f));
    CHECK(migrated.settings.gridDivisions == 12);
    float dx, dy;
    defaultSnapshotPos(0, dx, dy);
    CHECK(approx(migrated.snapshots[0].x, dx));
    CHECK(approx(migrated.snapshots[0].y, dy));
}

// Sequential Out count: SetOutCount activates 1..N, shrinks clear assignments.
static void testOutCount()
{
    Engine e;
    e.init(makeDefaultState());
    setSmoothing(e, 0.f);
    Command c = cmd(CmdType::SetOutCount);
    c.a = 10;
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    State s; float outs[kMaxOuts];
    e.readMirror(s, outs);
    CHECK(s.outActive == lowMask<uint64_t>(10));

    // assign macro0 -> out 9, then shrink to 5: that assignment is cleared
    c = cmd(CmdType::SetAssignment);
    c.a = 0; c.b = 0; c.out = 9; c.x = 0.f; c.y = 1.f; c.curve = CurveLinear;
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    c = cmd(CmdType::SetOutCount);
    c.a = 5;
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(s.outActive == lowMask<uint64_t>(5));
    CHECK(s.assignCount[0] == 0);

    // growing again does not restore cleared assignments
    c = cmd(CmdType::SetOutCount);
    c.a = 12;
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(s.outActive == lowMask<uint64_t>(12));
    CHECK(s.assignCount[0] == 0);

    // clamp above max
    c = cmd(CmdType::SetOutCount);
    c.a = 999;
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(activeCount(s.outActive) == kMaxOuts);
}

// Matrix view: same X/Y cursor over fixed grid cells; free x/y preserved.
static void testMatrixView()
{
    Engine e;
    State st = makeDefaultState();
    st.snapshotActive = 0x3;   // S1, S2
    for (int m = 0; m < kMaxMacros; ++m) {
        st.snapshots[0].values[m] = 0.f;
        st.snapshots[1].values[m] = 0.f;
    }
    st.snapshots[1].values[0] = 1.f;
    st.snapshots[0].x = 0.2f; st.snapshots[0].y = 0.2f;   // free positions
    st.snapshots[1].x = 0.8f; st.snapshots[1].y = 0.8f;
    e.init(st);
    setSmoothing(e, 0.f);

    Command c = cmd(CmdType::SetSettings);
    c.settings = st.settings;
    c.settings.smoothingMs = 0.f;
    c.settings.morphView = 1;
    CHECK(e.pushCommand(c));
    e.setMorphXInput(0.3f); e.setMorphYInput(0.9f);   // S2 cell center
    e.tick(0.001f);
    CHECK(approx(e.macroValue(0), 1.f));
    e.setMorphXInput(0.1f); e.setMorphYInput(0.9f);   // S1 cell center
    e.tick(0.001f);
    CHECK(approx(e.macroValue(0), 0.f));
    e.setMorphXInput(0.2f); e.setMorphYInput(0.9f);   // midpoint
    e.tick(0.001f);
    CHECK(approx(e.macroValue(0), 0.5f));

    State s; float outs[kMaxOuts];
    e.readMirror(s, outs);
    CHECK(s.settings.morphView == 1);
    CHECK(approx(s.snapshots[0].x, 0.2f));   // free positions untouched
    CHECK(approx(s.snapshots[1].x, 0.8f));

    c = cmd(CmdType::SetSettings);
    c.settings = s.settings;
    c.settings.morphView = 0;
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(s.settings.morphView == 0);
}

// Armed Load A/B: a note (or click) loads the scene and consumes the arm.
static void testArmedScene()
{
    Engine e;
    State st = makeDefaultState();
    for (int m = 0; m < kMaxMacros; ++m) {
        st.snapshots[1].values[m] = 1.f;    // S2 = all 1
        st.snapshots[2].values[m] = 0.7f;   // S3 = 0.7
    }
    e.init(st);
    setSmoothing(e, 0.f);

    // fader 0 -> A active: arm A, note for S2 loads A instantly
    Command c = cmd(CmdType::SetArmScene);
    c.a = 0;
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    State s; float outs[kMaxOuts];
    e.readMirror(s, outs);
    CHECK(s.armedScene == 0);
    e.triggerNote(61, 100);   // baseNote 60 -> slot 1
    e.tick(0.001f);
    CHECK(e.sceneA() == 1);
    CHECK(approx(e.macroValue(0), 1.f));
    e.readMirror(s, outs);
    CHECK(s.armedScene == -1);   // consumed

    // arm B with fader 0 (B inactive): note prepares B only, macros unchanged
    c = cmd(CmdType::SetArmScene);
    c.a = 1;
    CHECK(e.pushCommand(c));
    e.triggerNote(62, 100);   // slot 2
    e.tick(0.001f);
    CHECK(e.sceneB() == 2);
    CHECK(approx(e.macroValue(0), 1.f));
    e.readMirror(s, outs);
    CHECK(s.armedScene == -1);

    // SetFaderAB also disarms
    c = cmd(CmdType::SetArmScene);
    c.a = 0;
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    c = cmd(CmdType::SetFaderAB);
    c.a = 2; c.b = -1;
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(s.armedScene == -1);
    CHECK(e.sceneA() == 2);
}

// v3: morphView roundtrip; v2 migration truncates snapshots and normalizes outs.
static void testMigrationV3()
{
    Engine e;
    e.init(makeDefaultState());
    Command c = cmd(CmdType::SetSettings);
    c.settings.morphView = 1;
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    State s; float outs[kMaxOuts];
    CHECK(e.readMirror(s, outs));
    const auto tree = persistence::stateToTree(s);
    State loaded;
    CHECK(persistence::treeToState(tree, loaded));
    CHECK(loaded.settings.morphView == 1);

    juce::ValueTree v2("Bimbieras");
    v2.setProperty("version", 2, nullptr);
    juce::ValueTree snaps("Snapshots");
    snaps.setProperty("activeMask", static_cast<int>(0xFFFFFFFFu), nullptr);   // 32 slots
    v2.addChild(snaps, -1, nullptr);
    juce::ValueTree outsV2("Outs");
    outsV2.setProperty("activeMask",
        static_cast<int64_t>((1ull << 0) | (1ull << 6) | (1ull << 12) | (1ull << 18)), nullptr);
    v2.addChild(outsV2, -1, nullptr);
    State mig;
    CHECK(persistence::treeToState(v2, mig));
    CHECK(activeCount(mig.snapshotActive) == kMaxSnapshots);   // 32 -> 25
    CHECK((mig.snapshotActive & (1u << 25)) == 0);
    CHECK(mig.outActive == lowMask<uint64_t>(4));              // group mask -> prefix
    CHECK(mig.settings.morphView == 0);                        // missing -> default
}

static void testRingOverflow()
{
    Engine e;
    e.init(makeDefaultState());
    int accepted = 0;
    for (int i = 0; i < 2000; ++i)
        if (e.pushCommand(cmd(CmdType::AddMacro)))
            ++accepted;
    CHECK(accepted < 2000);          // ring bounded, drops instead of corrupting
    e.tick(0.001f);
    State s; float outs[kMaxOuts];
    CHECK(e.readMirror(s, outs));
    CHECK(activeCount(s.macroActive) <= kMaxMacros);
}

int main()
{
    testDefaultState();
    testMappingSumClamp();
    testInvertedRange();
    testCurves();
    testSnapshots();
    testFader();
    testScenes();
    testNoteMorph();
    testMorphSurface();
    testCurvePoints();
    testSmoothingAndStandby();
    testSmoothing3s();
    testRealtimeMacroFaderRecall();
    testCapacities();
    testRemovalClears();
    testOutReveal();
    testOut60();
    testOutCount();
    testMatrixView();
    testArmedScene();
    testSerialization();
    testMigrationV3();
    testRingOverflow();

    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
