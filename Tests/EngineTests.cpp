// Bimbieras engine unit tests — no FL Studio, no GUI (Q17).
// Round 9 (PLAN.md E2): 12 fixed assignment rows with LED masks, freeze
// semantics, note stack, matrix instant recall, autonomous cursor (#4), v5 state.
#include "Engine/Engine.h"
#include "Engine/Curve.h"
#include "State/Persistence.h"
#include "UI/CurvePresets.h"

#include <cmath>
#include <cstdio>
#include <cstring>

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

// Row k of macro m bound to out `row` (default A1..A12) and switched on (D2).
static void bindRow(Engine& e, int m, int k, int out, bool on = true)
{
    Command c = cmd(CmdType::SetAssignment);
    c.a = m; c.b = k; c.out = out;
    CHECK(e.pushCommand(c));
    Command d = cmd(CmdType::SetAssignActive);
    d.a = m; d.b = k; d.x = on ? 1.f : 0.f;
    CHECK(e.pushCommand(d));
    e.tick(0.001f);
}

static void setMacroActive(Engine& e, int m, bool on)
{
    Command c = cmd(CmdType::SetMacroActive);
    c.a = m; c.x = on ? 1.f : 0.f;
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
}

// takeOutChangedMask() consumes: drain it before the step under test, or an
// earlier emission makes a "nothing was sent" assertion pass on its own.
static void drainMask(Engine& e) { e.takeOutChangedMask(); }

static void setSettings(Engine& e, const Settings& s)
{
    Command c = cmd(CmdType::SetSettings);
    c.settings = s;
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
}

static void testDefaultState()
{
    Engine e;
    e.init(makeDefaultState());
    State s; float outs[kMaxOuts];
    CHECK(e.readMirror(s, outs));
    CHECK(s.macroActive == 0b11u);                   // M1 + M2 (D2)
    CHECK(activeCount(s.snapshotActive) == kInitialSnapshots);
    CHECK(activeCount(s.outActive) == kInitialOuts); // A1..A12 (D13)
    CHECK(s.outActive == lowMask<uint64_t>(kInitialOuts));
    for (int m = 0; m < kMaxMacros; ++m) {
        CHECK(s.assignCount[m] == kMaxAssignments);  // 12 always-visible rows
        for (int k = 0; k < kMaxAssignments; ++k) {
            CHECK(s.assigns[m][k].out == k);         // row k -> A(k+1)
            CHECK(!s.assigns[m][k].active);          // all inactive at start
        }
    }
    // Nothing is fed: every out stays silent at 0 (no 0-sends, D3).
    for (int i = 0; i < kInitialOuts; ++i)
        CHECK(approx(outs[i], 0.f));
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

    // macro 0 row 0 -> out 0, macro 1 row 0 -> out 0: curve sums, clamped.
    bindRow(e, 0, 0, 0);
    bindRow(e, 1, 0, 0);
    e.setMacroInput(0, 0.5f);
    e.setMacroInput(1, 0.5f);
    e.tick(0.001f);
    State s; float outs[kMaxOuts];
    e.readMirror(s, outs);
    CHECK(approx(outs[0], 1.0f));   // 0.5 + 0.5

    e.setMacroInput(0, 1.f);
    e.setMacroInput(1, 1.f);
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(approx(outs[0], 1.0f));   // 2.0 clamped

    // Only active macros feed an out (D2).
    setMacroActive(e, 1, false);
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(approx(outs[0], 1.0f));   // macro 0 alone
    CHECK(outs[1] == 0.f);          // untouched out stays silent
}

// D6/D7: the curve endpoints carry the range - an inverted curve (Y 1 -> 0)
// replaces the old min/max inversion.
static void testInvertedCurve()
{
    Engine e;
    e.init(makeDefaultState());
    setSmoothing(e, 0.f);
    bindRow(e, 0, 0, 0);

    Command c = cmd(CmdType::SetCurvePoints);
    c.a = 0; c.b = 0; c.ptCount = 2;
    c.pts[0] = { 0.f, 1.f };
    c.pts[1] = { 1.f, 0.f };
    CHECK(e.pushCommand(c));
    e.setMacroInput(0, 0.25f);
    e.tick(0.001f);
    State s; float outs[kMaxOuts];
    e.readMirror(s, outs);
    CHECK(approx(outs[0], 0.75f));

    const CurvePoint pts[2] = { { 0.f, 1.f }, { 1.f, 0.f } };
    CHECK(approx(applyCurvePoints(pts, 2, 0.f), 1.f));
    CHECK(approx(applyCurvePoints(pts, 2, 1.f), 0.f));
}

// D3: deactivating the only feeding row freezes the point on its last value.
static void testFreezeSemantics()
{
    Engine e;
    e.init(makeDefaultState());
    setSmoothing(e, 0.f);
    bindRow(e, 0, 0, 3);
    CHECK(e.takeOutChangedMask() == 0);   // #8: switching a row on never emits

    e.setMacroInput(0, 0.6f);
    e.tick(0.001f);
    State s; float outs[kMaxOuts];
    e.readMirror(s, outs);
    CHECK(approx(outs[3], 0.6f));
    CHECK((e.takeOutChangedMask() & (1ull << 3)) != 0);

    bindRow(e, 0, 0, 3, false);   // LED off
    e.setMacroInput(0, 0.1f);      // macro moves, but the row is dead
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(approx(outs[3], 0.6f));  // frozen, not 0
    CHECK(e.takeOutChangedMask() == 0);

    // Second row still feeding the same point keeps it live.
    bindRow(e, 1, 3, 3);
    e.setMacroInput(1, 0.2f);
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(approx(outs[3], 0.2f));

    // Switching the first row back on applies the current computed value.
    drainMask(e);
    bindRow(e, 0, 0, 3, true);
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(approx(outs[3], 0.3f));   // 0.1 + 0.2
    // The out never lost feed (row 2 of macro 1 holds it), so this is a second
    // source on a live out: the sum changed and #8 sends it. The silent case is
    // a re-feed after a freeze - see testEmissionContract.
    CHECK((e.takeOutChangedMask() & (1ull << 3)) != 0);

    // A macro switched off freezes its outs too (D2 + D3).
    setMacroActive(e, 1, false);
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(approx(outs[3], 0.1f));   // only macro 0 feeds now
    // The out had a live baseline and its sum changed: emitted (#8 decision).
    CHECK((e.takeOutChangedMask() & (1ull << 3)) != 0);
}

// #8: FL is told about an out only when its value changes from the last value
// handed to the host. Assigning/enabling a row, macro or out, freezing and a
// restored .flp adopt the computed value silently, so a tuned target never
// jumps; the real-time inputs (macro knobs) keep emitting every change.
static void testEmissionContract()
{
    Engine e;
    e.init(makeDefaultState());
    setSmoothing(e, 0.f);
    State s; float outs[kMaxOuts];

    // init + first tick: nothing fed, nothing sent
    e.tick(0.001f);
    CHECK(e.takeOutChangedMask() == 0);

    // macro parked at 0.6 BEFORE the row is switched on
    e.setMacroInput(0, 0.6f);
    e.tick(0.001f);
    CHECK(e.takeOutChangedMask() == 0);   // no out has feed yet

    bindRow(e, 0, 0, 3);                  // A4 gains its first feed
    e.readMirror(s, outs);
    CHECK(approx(outs[3], 0.6f));         // the engine applies the value...
    CHECK(e.takeOutChangedMask() == 0);   // ... and FL is not told (the #8 bug)

    // a macro move after the baseline is a real change: sent as an SDK value
    e.setMacroInput(0, 0.7f);
    e.tick(0.001f);
    CHECK((e.takeOutChangedMask() & (1ull << 3)) != 0);
    CHECK(e.outSdkValue(3) == static_cast<intptr_t>(0.7f * kOutScale));

    // re-applying the same value never emits
    e.setMacroInput(0, 0.7f);
    e.tick(0.001f);
    e.tick(0.001f);
    CHECK(e.takeOutChangedMask() == 0);

    // freeze: the row LED off holds the value and sends nothing
    bindRow(e, 0, 0, 3, false);
    e.setMacroInput(0, 0.2f);
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(approx(outs[3], 0.7f));         // frozen on the last value
    CHECK(e.takeOutChangedMask() == 0);

    // re-enabling adopts 0.2 silently: FL keeps the position it was left at
    bindRow(e, 0, 0, 3, true);
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(approx(outs[3], 0.2f));
    CHECK(e.takeOutChangedMask() == 0);

    // a second source on a live out: enabling adds nothing (0 + 0.2) so it stays
    // silent, but moving that macro changes the sum and is emitted
    bindRow(e, 1, 5, 3);
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(approx(outs[3], 0.2f));
    CHECK(e.takeOutChangedMask() == 0);
    e.setMacroInput(1, 0.3f);
    e.tick(0.001f);
    CHECK((e.takeOutChangedMask() & (1ull << 3)) != 0);

    // removing that source changes the sum the same way: emitted
    setMacroActive(e, 1, false);
    e.tick(0.001f);
    CHECK((e.takeOutChangedMask() & (1ull << 3)) != 0);

    // a macro that owned the out alone freezes it and re-arms silently (D2 + #8)
    setMacroActive(e, 0, false);
    e.tick(0.001f);
    CHECK(e.takeOutChangedMask() == 0);
    setMacroActive(e, 0, true);
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(approx(outs[3], 0.2f));
    CHECK(e.takeOutChangedMask() == 0);

    // switching a new out on around a live row: silent baseline, then emitted
    bindRow(e, 0, 7, 20);                  // A21 still inactive -> no feed
    e.tick(0.001f);
    CHECK(e.takeOutChangedMask() == 0);
    Command a = cmd(CmdType::AddOut);
    a.a = 20;
    CHECK(e.pushCommand(a));
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK((s.outActive & (1ull << 20)) != 0);
    CHECK(approx(outs[20], 0.2f));
    CHECK(e.takeOutChangedMask() == 0);    // #8: activating an out never emits
    e.setMacroInput(0, 0.45f);
    e.tick(0.001f);
    CHECK((e.takeOutChangedMask() & ((1ull << 3) | (1ull << 20)))
          == ((1ull << 3) | (1ull << 20)));   // both live outs follow

    // a restored .flp adopts its values silently; the next change moves FL
    e.readMirror(s, outs);
    State loaded = s;
    loaded.macros[0] = 0.9f;
    e.requestFullState(loaded);
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(approx(outs[3], 0.9f));
    CHECK(approx(outs[20], 0.9f));
    CHECK(e.takeOutChangedMask() == 0);    // #8: reload never jumps the target
    e.setMacroInput(0, 0.85f);
    e.tick(0.001f);
    CHECK((e.takeOutChangedMask() & ((1ull << 3) | (1ull << 20)))
          == ((1ull << 3) | (1ull << 20)));

    // converged: standby sends nothing
    for (int i = 0; i < 5; ++i)
        e.tick(0.001f);
    CHECK(e.takeOutChangedMask() == 0);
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
    for (int m = 0; m < kMaxMacros; ++m)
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

// 2b + D4: note stack - newest note drives the morph, note-off retriggers the
// newest remaining note, an empty stack holds the position.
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

    // retrigger mid-morph starts from current values (newest note wins)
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
    Settings st2 = st.settings;
    st2.velocityMode = true;
    st2.minTimeMs = 10.f;
    st2.maxTimeMs = 1000.f;
    setSettings(e, st2);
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

static void testNoteStack()
{
    Engine e;
    State st = makeDefaultState();
    for (int m = 0; m < kMaxMacros; ++m) {
        st.snapshots[0].values[m] = 1.f;   // note 60 (long)
        st.snapshots[1].values[m] = 0.f;   // note 61 (quick)
    }
    st.settings.smoothingMs = 0.f;    // set BEFORE init: setSmoothing() would reset the rest
    st.settings.velocityMode = true;
    st.settings.minTimeMs = 10.f;
    st.settings.maxTimeMs = 1000.f;
    e.init(st);

    // long low-velocity note: 1000 ms morph to 1
    e.triggerNote(60, 1);
    for (int i = 0; i < 1100; ++i) e.tick(0.001f);
    CHECK(approx(e.macroValue(0), 1.f));

    // quick high-velocity note on top: 10 ms morph to 0
    e.triggerNote(61, 127);
    e.tick(0.02f);
    CHECK(approx(e.macroValue(0), 0.f));

    // releasing the newest note retriggers the previous one with ITS velocity
    e.releaseNote(61);
    e.tick(0.5f);
    CHECK(approx(e.macroValue(0), 0.5f));   // mid 1000 ms morph
    e.tick(0.6f);
    CHECK(approx(e.macroValue(0), 1.f));

    // releasing the last note holds the current position (D4)
    e.releaseNote(60);
    for (int i = 0; i < 10; ++i) e.tick(0.001f);
    CHECK(approx(e.macroValue(0), 1.f));

    // chord: a non-newest note-off must not disturb the active morph target
    e.triggerNote(60, 127);   // newest = 60 (target 1)
    e.tick(0.02f);
    CHECK(approx(e.macroValue(0), 1.f));
    e.triggerNote(61, 127);   // newest = 61 (target 0)
    e.tick(0.02f);
    CHECK(approx(e.macroValue(0), 0.f));
    e.releaseNote(60);        // older note released -> stays on 61
    for (int i = 0; i < 50; ++i) e.tick(0.001f);
    CHECK(approx(e.macroValue(0), 0.f));
    e.releaseNote(61);
    for (int i = 0; i < 50; ++i) e.tick(0.001f);
    CHECK(approx(e.macroValue(0), 0.f));   // empty stack holds

    // a note-off for a note that was never held is a no-op
    e.releaseNote(70);
    e.tick(0.001f);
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

// 2d + D7: editable breakpoints, endpoints keep their Y (X stays 0 / 1).
static void testCurvePoints()
{
    Engine e;
    e.init(makeDefaultState());
    setSmoothing(e, 0.f);
    bindRow(e, 0, 0, 0);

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

    // unsorted interior points get sorted; endpoint X is forced, Y is free
    c = cmd(CmdType::SetCurvePoints);
    c.a = 0; c.b = 0;
    c.ptCount = 4;
    c.pts[0] = { 0.2f, 0.9f };   // X forced to 0, Y kept
    c.pts[1] = { 0.7f, 0.2f };
    c.pts[2] = { 0.3f, 0.4f };
    c.pts[3] = { 0.9f, 0.1f };   // X forced to 1, Y kept
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(s.assigns[0][0].pointCount == 4);
    CHECK(approx(s.assigns[0][0].points[0].x, 0.f));
    CHECK(approx(s.assigns[0][0].points[0].y, 0.9f));
    CHECK(approx(s.assigns[0][0].points[1].x, 0.3f));
    CHECK(approx(s.assigns[0][0].points[2].x, 0.7f));
    CHECK(approx(s.assigns[0][0].points[3].x, 1.f));
    CHECK(approx(s.assigns[0][0].points[3].y, 0.1f));

    // the stored endpoint Y is what the transfer actually produces
    c = cmd(CmdType::SetCurvePoints);
    c.a = 0; c.b = 0;
    c.ptCount = 2;
    c.pts[0] = { 0.f, 0.4f };
    c.pts[1] = { 1.f, 0.8f };
    CHECK(e.pushCommand(c));
    e.setMacroInput(0, 0.f);
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(approx(outs[0], 0.4f));
    e.setMacroInput(0, 1.f);
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(approx(outs[0], 0.8f));

    // a preset switch regenerates the curve (drops the breakpoints)
    c = cmd(CmdType::SetAssignment);
    c.a = 0; c.b = 0; c.out = 0; c.curve = CurveExp;
    CHECK(e.pushCommand(c));
    e.setMacroInput(0, 0.5f);
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(s.assigns[0][0].pointCount == 0);
    CHECK(approx(outs[0], 0.25f));   // exp(0.5)

    // changing the target point keeps the edited curve and the LED
    c = cmd(CmdType::SetCurvePoints);
    c.a = 0; c.b = 0;
    c.ptCount = 3;
    c.pts[0] = { 0.f, 0.f };
    c.pts[1] = { 0.4f, 0.6f };
    c.pts[2] = { 1.f, 1.f };
    CHECK(e.pushCommand(c));
    c = cmd(CmdType::SetAssignment);
    c.a = 0; c.b = 0; c.out = 5; c.curve = CurveCustom;
    CHECK(e.pushCommand(c));
    e.setMacroInput(0, 0.5f);
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(s.assigns[0][0].pointCount == 3);
    CHECK(s.assigns[0][0].active);
    CHECK(approx(outs[5], 0.6f + (1.f - 0.6f) * ((0.5f - 0.4f) / 0.6f)));
}

// #5: an interior breakpoint that only *looks* like an endpoint (sub-pixel X gap
// beside a boundary) leaves a residual segment, so the emitted value jumps at the
// range end. Endpoint X has to be bit-exact 0 / 1 with Y free, and interiors must
// stay a visible segment away from both boundaries - in every path that can feed
// points in (command, .flp load, preset bank, generated preset).
static void testCurveBoundarySnap()
{
    Engine e;
    e.init(makeDefaultState());
    setSmoothing(e, 0.f);
    bindRow(e, 0, 0, 0);

    Command c = cmd(CmdType::SetCurvePoints);
    c.a = 0; c.b = 0;
    c.ptCount = 4;
    c.pts[0] = { 0.001f, 0.9f };    // endpoint: X welded to exactly 0, Y kept
    c.pts[1] = { 1.4f,    0.3f };   // interior past the right edge -> 1 - gap
    c.pts[2] = { -0.5f,   0.6f };   // interior past the left edge  -> gap
    c.pts[3] = { 0.9999f, 0.1f };   // endpoint: X welded to exactly 1, Y kept
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    State s; float outs[kMaxOuts];
    e.readMirror(s, outs);
    const Assignment& a = s.assigns[0][0];
    CHECK(a.pointCount == 4);                    // clamped: never dropped, never injected
    CHECK(a.points[0].x == 0.f);                 // exact, so approx() would not prove it
    CHECK(a.points[3].x == 1.f);
    CHECK(a.points[1].x == kCurveBoundaryGap);   // interiors arrive sorted by x
    CHECK(a.points[2].x == 1.f - kCurveBoundaryGap);
    CHECK(a.points[0].y == 0.9f);
    CHECK(a.points[3].y == 0.1f);

    // the stored endpoint Y is what the transfer produces at the range ends
    e.setMacroInput(0, 0.f);
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(approx(outs[0], 0.9f));
    e.setMacroInput(0, 1.f);
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(approx(outs[0], 0.1f));

    // normalizer is exact and idempotent (a canonical curve rewrites nothing)
    CurvePoint pts[3] = { { 0.3f, 0.5f }, { 0.9999f, 0.25f }, { 0.7f, 0.1f } };
    CHECK(normalizeCurvePoints(pts, 3));
    CHECK(pts[0].x == 0.f);
    CHECK(pts[2].x == 1.f);
    CHECK(pts[1].x == 1.f - kCurveBoundaryGap);
    CHECK(!normalizeCurvePoints(pts, 3));
    CHECK(!normalizeCurvePoints(pts, 1));

    // materialized presets already carry exact endpoints
    CurvePoint gen[kMaxCurvePoints];
    const int n = generatePresetPoints(CurveSCurve, gen, kMaxCurvePoints);
    CHECK(n == 9);
    CHECK(gen[0].x == 0.f);
    CHECK(gen[n - 1].x == 1.f);
    CHECK(gen[1].x >= kCurveBoundaryGap);
    CHECK(gen[n - 2].x <= 1.f - kCurveBoundaryGap);

    // .flp load welds the same way (a pre-fix file may hold sliver points)
    {
        juce::ValueTree root("Bimbieras");
        root.setProperty("version", persistence::kStateVersion, nullptr);
        juce::ValueTree assigns("Assignments");
        juce::ValueTree perMacro("A");
        perMacro.setProperty("i", 0, nullptr);
        perMacro.setProperty("count", 1, nullptr);
        juce::ValueTree item("a");
        item.setProperty("out", 0, nullptr);
        item.setProperty("active", 1, nullptr);
        item.setProperty("curve", CurveCustom, nullptr);
        item.setProperty("pc", 3, nullptr);
        juce::Array<juce::var> xy;
        xy.add(0.001);  xy.add(0.8);
        xy.add(0.9995); xy.add(0.4);
        xy.add(1.0002); xy.add(0.2);
        item.setProperty("pts", juce::var(xy), nullptr);
        perMacro.addChild(item, -1, nullptr);
        assigns.addChild(perMacro, -1, nullptr);
        root.addChild(assigns, -1, nullptr);
        State loaded;
        CHECK(persistence::treeToState(root, loaded));
        const Assignment& la = loaded.assigns[0][0];
        CHECK(la.pointCount == 3);
        CHECK(la.points[0].x == 0.f);
        CHECK(la.points[2].x == 1.f);
        CHECK(la.points[1].x == 1.f - kCurveBoundaryGap);
        CHECK(la.points[0].y == 0.8f);
    }

    // preset bank keeps the same contract, and the free endpoint Y survives (D7)
    {
        const juce::File file = juce::File::getSpecialLocation(juce::File::tempDirectory)
                                    .getChildFile("bimbieras-boundary-test.bin");
        file.deleteFile();
        CurvePresets bank(file);
        CHECK(bank.load());
        CurvePoint sliver[3] = { { 0.2f, 1.f }, { 0.9999f, 0.5f }, { 0.8f, 0.f } };
        CHECK(bank.addOrReplace("Sliver", sliver, 3));
        const auto* en = bank.entry(0);
        CHECK(en != nullptr);
        if (en != nullptr) {
            CHECK(en->pts[0].x == 0.f);
            CHECK(en->pts[2].x == 1.f);
            CHECK(en->pts[1].x == 1.f - kCurveBoundaryGap);
            CHECK(en->pts[0].y == 1.f);
            CHECK(en->pts[2].y == 0.f);
        }
        file.deleteFile();
    }
}

// Deterministic morph surface: S0=(0,1) macro0=1, S1=(1,1) macro0=0,
// S2/S3 at the bottom corners with macro0=0. Macro 0 feeds A1.
static void setupSquareSurface(Engine& e)
{
    bindRow(e, 0, 0, 0);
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

// Real-time baseline (#7): macro knobs and snapshot recall stay instant; the
// A/B fader glides on takeover from another drive source, then is real-time
// once settled. All of them take over from a running cursor glide.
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

    e.setFaderInput(0.5f);                   // A=S0(1), B=S1(0) -> target 0.5
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(outs[0] > 0.7f && outs[0] < 0.75f);   // A/B takeover glides from 0.75 (#7)
    for (int i = 0; i < 3100; ++i)
        e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(approx(outs[0], 0.5f, 1e-3f));        // settled at the fader target
    e.setFaderInput(0.75f);                     // A=1, B=0 -> macro 1-0.75 = 0.25
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(approx(outs[0], 0.25f, 1e-3f));       // steady-state fader is real-time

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
    for (int i = 0; i < 60; ++i)
        e.pushCommand(cmd(CmdType::AddSnapshot));
    for (int i = 0; i < 80; ++i)
        e.pushCommand(cmd(CmdType::AddOut));
    e.tick(0.001f);
    State s; float outs[kMaxOuts];
    e.readMirror(s, outs);
    CHECK(activeCount(s.macroActive) == 2);          // fixed 10 cells, 2 active (D2)
    CHECK(activeCount(s.snapshotActive) == kMaxSnapshots);
    CHECK(activeCount(s.outActive) == kMaxOuts);
    CHECK(kMaxOuts == 60);
    CHECK(kMaxSnapshots == 25);
    CHECK(kMaxAssignments == 12);

    // every macro owns exactly 12 rows; out-of-range rows are refused
    for (int m = 0; m < kMaxMacros; ++m)
        CHECK(s.assignCount[m] == kMaxAssignments);
    Command c = cmd(CmdType::SetAssignment);
    c.a = 0; c.b = kMaxAssignments; c.out = 0;
    CHECK(e.pushCommand(c));
    c = cmd(CmdType::SetAssignActive);
    c.a = 0; c.b = kMaxAssignments; c.x = 1.f;
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(s.assignCount[0] == kMaxAssignments);

    // macro slots beyond 10 do not exist
    Command big = cmd(CmdType::SetMacroActive);
    big.a = kMaxMacros; big.x = 1.f;
    CHECK(e.pushCommand(big));
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(activeCount(s.macroActive) == 2);
}

// D2: deactivating a macro keeps assignments; removing a point orphans its
// rows (LED off + back to A1) but never deletes them or their curves.
static void testRemovalKeepsRows()
{
    Engine e;
    e.init(makeDefaultState());
    setSmoothing(e, 0.f);
    bindRow(e, 1, 0, 0);          // macro 1 row 0 -> A1 (shared with macro 0)
    bindRow(e, 0, 0, 0);

    Command c = cmd(CmdType::SetCurvePoints);
    c.a = 0; c.b = 0; c.ptCount = 3;
    c.pts[0] = { 0.f, 0.f };
    c.pts[1] = { 0.5f, 0.25f };
    c.pts[2] = { 1.f, 1.f };
    CHECK(e.pushCommand(c));
    e.tick(0.001f);

    setMacroActive(e, 2, true);   // was already inactive -> now on
    setMacroActive(e, 2, false);  // and off again
    State s; float outs[kMaxOuts];
    e.readMirror(s, outs);
    CHECK(s.assignCount[2] == kMaxAssignments);   // rows kept (D2)

    Command r = cmd(CmdType::RemoveOut);
    r.a = 0;
    CHECK(e.pushCommand(r));
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK((s.outActive & 1ull) == 0);
    CHECK(s.assignCount[0] == kMaxAssignments);   // rows kept
    CHECK(!s.assigns[0][0].active);               // LED cleared
    CHECK(s.assigns[0][0].out == 0);              // falls back to A1
    CHECK(s.assigns[0][0].pointCount == 3);       // curve kept (D2)
    CHECK(!s.assigns[1][0].active);
}

static void testOutReveal()
{
    Engine e;
    e.init(makeDefaultState());
    setSmoothing(e, 0.f);
    Command c = cmd(CmdType::AddOut);
    c.a = 7;   // reveal exact slot
    CHECK(e.pushCommand(c));
    bindRow(e, 0, 0, 7);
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
    c.a = 59;
    CHECK(e.pushCommand(c));
    bindRow(e, 0, 11, 59);   // last row -> A60
    CHECK(e.takeOutChangedMask() == 0);   // #8: revealing an out never emits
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
    CHECK(!s.assigns[0][11].active);
    CHECK(s.assigns[0][11].out == 0);
    CHECK(e.takeOutChangedMask() == 0);   // no 0-send on removal (links killed instead)
}

// Sequential point count: SetOutCount activates A1..N, shrinking orphans rows.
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

    // rows 10, 11 pointed at A11/A12 which are gone -> LED off, back to A1
    e.readMirror(s, outs);
    CHECK(!s.assigns[0][10].active && s.assigns[0][10].out == 0);
    CHECK(!s.assigns[0][11].active && s.assigns[0][11].out == 0);

    // a live row survives the shrink and keeps its curve
    bindRow(e, 0, 3, 4);
    c = cmd(CmdType::SetCurvePoints);
    c.a = 0; c.b = 3; c.ptCount = 2;
    c.pts[0] = { 0.f, 0.2f };
    c.pts[1] = { 1.f, 0.6f };
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    // #8: editing the mapping of a live out is a real value change -> emitted.
    CHECK((e.takeOutChangedMask() & (1ull << 4)) != 0);
    c = cmd(CmdType::SetOutCount);
    c.a = 8;
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(s.outActive == lowMask<uint64_t>(8));
    CHECK(s.assigns[0][3].active);
    CHECK(s.assigns[0][3].out == 4);
    CHECK(s.assigns[0][3].pointCount == 2);
    CHECK(e.takeOutChangedMask() == 0);   // #8: shrinking away outs sends no 0

    // growing again does not restore orphaned rows
    c = cmd(CmdType::SetOutCount);
    c.a = 12;
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(s.outActive == lowMask<uint64_t>(12));
    CHECK(!s.assigns[0][10].active);
    CHECK(e.takeOutChangedMask() == 0);   // #8: re-activating silent outs stays quiet

    // clamp above max
    c = cmd(CmdType::SetOutCount);
    c.a = 999;
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(activeCount(s.outActive) == kMaxOuts);
}

// D5: matrix is an alternative view of the same cursor; switching views never
// moves the macros, and stored free positions stay untouched.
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

    Settings s2 = st.settings;
    s2.smoothingMs = 0.f;
    s2.morphView = 1;
    setSettings(e, s2);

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

    // switch back to Free (#7 overrides D5 here): the macros glide from the
    // held matrix value to the Free surface target at the cursor - no jump.
    const float before = e.macroValue(0);
    s2.morphView = 0;
    s2.smoothingMs = 500.f;
    setSettings(e, s2);
    e.tick(0.001f);
    CHECK(approx(e.macroValue(0), before, 0.02f));   // smoothstep start: barely moved
    for (int i = 0; i < 600; ++i) e.tick(0.001f);
    const float converged = e.macroValue(0);
    CHECK(std::fabs(converged - before) > 0.05f);    // actually transitioned
    // the glide target equals the instant (smoothing 0) switch value
    s2.morphView = 1;
    setSettings(e, s2);
    e.tick(0.001f);
    s2.morphView = 0;
    s2.smoothingMs = 0.f;
    setSettings(e, s2);
    e.tick(0.001f);
    CHECK(approx(e.macroValue(0), converged));

    // ... and a snapshot edit in matrix mode never re-evaluates the macros
    s2.morphView = 1;
    setSettings(e, s2);
    const float beforePos = e.macroValue(0);
    Command p = cmd(CmdType::SetSnapshotPos);
    p.a = 0; p.x = 0.9f; p.y = 0.9f;
    CHECK(e.pushCommand(p));
    e.tick(0.001f);
    CHECK(approx(e.macroValue(0), beforePos));
}

// #7: Free<->Matrix view switches and Auto ON glide the macros from their
// current effective values to the new mode's target over smoothingMs; direct
// macro/fader writes and note morphs take over in real time.
static void testModeTransitionGlide()
{
    Engine e;
    e.init(makeDefaultState());
    setupSquareSurface(e);          // only S1 (top-left) = 1, row 0 -> A1
    State s; float outs[kMaxOuts];

    // park the cursor at an interior point with smoothing OFF (a running
    // cursor glide would keep evaluating across the view switch). The exact
    // blend depends on the Delaunay diagonal, so measure it once; the square
    // centre sits ON the diagonal and would evaluate to a corner value.
    setSmoothing(e, 0.f);
    e.setMorphXInput(0.25f);
    e.setMorphYInput(0.75f);
    e.tick(0.001f);
    e.readMirror(s, outs);
    const float centerVal = outs[0];
    CHECK(centerVal > 0.05f && centerVal < 0.95f);
    setSmoothing(e, 500.f);
    e.readMirror(s, outs);          // pick up smoothing 500 for the switches

    // Free->Matrix holds the macros (D5); recall S2 (all 0) is instant there.
    Settings ms = s.settings;
    ms.morphView = 1;
    setSettings(e, ms);
    CHECK(approx(e.macroValue(0), centerVal, 1e-3f));
    Command c = cmd(CmdType::RecallSnapshot);
    c.a = 1;
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    CHECK(approx(e.macroValue(0), 0.f));

    // Matrix->Free: glide 0 -> centerVal, smoothstep, lands on the surface target.
    ms.morphView = 0;
    setSettings(e, ms);
    e.tick(0.001f);
    CHECK(e.macroValue(0) < centerVal * 0.05f);     // barely moved at the start
    for (int i = 0; i < 250; ++i) e.tick(0.001f);
    const float mid = e.macroValue(0);
    CHECK(mid > centerVal * 0.3f && mid < centerVal * 0.7f);   // gliding, not instant
    for (int i = 0; i < 400; ++i) e.tick(0.001f);
    CHECK(approx(e.macroValue(0), centerVal, 1e-3f));   // converged

    // smoothing 0: the same switch is instant.
    ms.morphView = 1;
    setSettings(e, ms);
    e.tick(0.001f);
    CHECK(e.pushCommand(c));                        // recall S2 -> 0
    e.tick(0.001f);
    ms.morphView = 0;
    ms.smoothingMs = 0.f;
    setSettings(e, ms);
    e.tick(0.001f);
    CHECK(approx(e.macroValue(0), centerVal, 1e-3f));

    // knob takeover mid-glide: the direct value wins, the glide is cancelled.
    ms.smoothingMs = 500.f;
    ms.morphView = 1;
    setSettings(e, ms);
    e.tick(0.001f);
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    ms.morphView = 0;
    setSettings(e, ms);                             // glide 0 -> 0.25 starts
    e.tick(0.001f);
    e.setMacroInput(0, 0.7f);
    e.tick(0.001f);
    CHECK(approx(e.macroValue(0), 0.7f));
    e.tick(0.001f);
    CHECK(approx(e.macroValue(0), 0.7f));           // cancelled: value holds

    // fader takeover mid-glide: the glide retargets to A/B (A = S0 = 1 at
    // fader 0) and chases it; the fader is real-time once settled.
    ms.morphView = 1;
    setSettings(e, ms);
    e.tick(0.001f);
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    ms.morphView = 0;
    setSettings(e, ms);                             // glide 0 -> centerVal starts
    e.tick(0.001f);
    e.setFaderInput(0.f);                           // A/B takeover: retarget to 1
    e.tick(0.001f);
    CHECK(e.macroValue(0) < centerVal * 0.5f);      // still near 0, gliding up
    for (int i = 0; i < 600; ++i) e.tick(0.001f);
    CHECK(approx(e.macroValue(0), 1.f, 1e-3f));     // landed on the fader target
    e.setFaderInput(0.5f);                          // steady state: real-time
    e.tick(0.001f);
    CHECK(approx(e.macroValue(0), 0.5f, 1e-3f));

    // note morph takes over from the current effective values (no snap).
    ms.morphView = 1;
    setSettings(e, ms);
    e.tick(0.001f);
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    ms.morphView = 0;
    setSettings(e, ms);
    for (int i = 0; i < 250; ++i) e.tick(0.001f);
    const float midGlide = e.macroValue(0);
    CHECK(midGlide > centerVal * 0.3f && midGlide < centerVal * 0.7f);
    e.triggerNote(60, 100);                         // slot 0 = S1 (1), MorphTime 100 ms
    e.tick(0.001f);
    CHECK(e.macroValue(0) >= midGlide && e.macroValue(0) < 1.f);
    for (int i = 0; i < 150; ++i) e.tick(0.001f);
    CHECK(approx(e.macroValue(0), 1.f, 1e-3f));

    // Auto ON in Free with macros off the surface: the macros glide to the
    // moving surface while the ball flies immediately (retarget, no pause and
    // no jump at the end).
    e.readMirror(s, outs);
    Settings as = s.settings;
    as.autoMorphOn = false;
    setSettings(e, as);
    e.setMacroInput(0, 0.9f);                       // knob value off the surface
    e.tick(0.001f);
    as.autoMorphOn = true;
    setSettings(e, as);                             // glide 0.9 -> surface(cursor)
    const float xAtOn = e.morphX();
    e.tick(0.001f);
    CHECK(std::fabs(e.morphX() - xAtOn) > 1e-6f);   // ball flies at once (no hold)
    CHECK(e.macroValue(0) < 0.9f);                  // macros glide down to surface
    for (int i = 0; i < 600; ++i) e.tick(0.001f);   // past smoothingMs: settled
    const float settled = e.macroValue(0);
    CHECK(settled < 0.85f && settled > 0.05f);      // chased down to the surface
    for (int i = 0; i < 50; ++i) e.tick(0.001f);
    CHECK(std::fabs(e.macroValue(0) - settled) > 1e-4f);   // real-time drive resumed

    // Auto ON while already at the surface target: no glide delay.
    as.autoMorphOn = false;
    setSettings(e, as);
    for (int i = 0; i < 100; ++i) e.tick(0.001f);
    const float xOff = e.morphX();
    as.autoMorphOn = true;
    setSettings(e, as);
    e.tick(0.001f);
    CHECK(std::fabs(e.morphX() - xOff) > 1e-6f);    // ball starts at once

    // Auto OFF: no glide, the macros hold.
    as.autoMorphOn = false;
    setSettings(e, as);
    const float held = e.macroValue(0);
    for (int i = 0; i < 100; ++i) e.tick(0.001f);
    CHECK(approx(e.macroValue(0), held));

    // Auto ON in Matrix: the marker moves, the macros are untouched (D5).
    e.readMirror(s, outs);
    Settings mx = s.settings;
    mx.morphView = 1;
    mx.autoMorphOn = true;
    setSettings(e, mx);
    const float mBefore = e.macroValue(0);
    const float xBefore = e.morphX();
    for (int i = 0; i < 200; ++i) e.tick(0.001f);
    CHECK(approx(e.macroValue(0), mBefore));
    CHECK(std::fabs(e.morphX() - xBefore) > 1e-4f);   // the marker still moves
}

// #7 (user scope extension): switching drive between the A/B fader and the
// Free/Matrix surface glides both ways from the current effective values;
// steady-state control stays real-time once the transition settles.
static void testAbSurfaceTakeover()
{
    Engine e;
    e.init(makeDefaultState());
    setupSquareSurface(e);              // S0 (top-left) = 1, others 0; row 0 -> A1
    State s; float outs[kMaxOuts];
    setSmoothing(e, 0.f);
    e.setMorphXInput(0.25f);
    e.setMorphYInput(0.75f);
    e.tick(0.001f);
    e.readMirror(s, outs);
    const float centerVal = outs[0];    // surface drive established (instant)
    CHECK(centerVal > 0.05f && centerVal < 0.95f);

    // Surface -> A/B: the fader takeover glides from the surface value up to A.
    setSmoothing(e, 500.f);
    e.setFaderInput(0.f);               // A = S0 = 1, B = S1 = 0
    e.tick(0.001f);
    CHECK(e.macroValue(0) > centerVal && e.macroValue(0) < 1.f);   // gliding up
    for (int i = 0; i < 600; ++i) e.tick(0.001f);
    CHECK(approx(e.macroValue(0), 1.f, 1e-3f));                    // settled at A

    // A/B -> Surface: moving the cursor takes over and glides back down.
    e.setMorphXInput(0.3f);
    e.tick(0.001f);
    CHECK(e.macroValue(0) < 1.f && e.macroValue(0) > 0.5f);        // gliding down
    for (int i = 0; i < 700; ++i) e.tick(0.001f);
    e.readMirror(s, outs);
    CHECK(e.macroValue(0) < 0.9f);                                 // came down from 1
    CHECK(approx(outs[0], e.macroValue(0), 1e-3f));                // tracks the surface

    // steady-state surface drive is real-time again: a cursor jump lands fast.
    setSmoothing(e, 0.f);
    e.setMorphXInput(0.f);
    e.setMorphYInput(1.f);              // S0 corner -> surface 1
    e.tick(0.001f);
    CHECK(approx(e.macroValue(0), 1.f, 1e-3f));
}

// D5: matrix recall is instant (no MorphTime morph).
static void testMatrixInstantRecall()
{
    Engine e;
    State st = makeDefaultState();
    for (int m = 0; m < kMaxMacros; ++m) {
        st.snapshots[0].values[m] = 1.f;
        st.snapshots[1].values[m] = 0.25f;
    }
    e.init(st);
    setSmoothing(e, 0.f);

    Command c = cmd(CmdType::RecallSnapshot);
    c.a = 1;
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    CHECK(e.macroValue(0) > 0.f && e.macroValue(0) < 0.25f);   // timed morph (Free)
    for (int i = 0; i < 200; ++i) e.tick(0.001f);
    CHECK(approx(e.macroValue(0), 0.25f));

    Settings s2 = st.settings;
    s2.smoothingMs = 0.f;
    s2.morphView = 1;
    setSettings(e, s2);
    c = cmd(CmdType::RecallSnapshot);
    c.a = 0;
    CHECK(e.pushCommand(c));
    e.tick(0.001f);
    CHECK(approx(e.macroValue(0), 1.f));      // instant in matrix
    CHECK(e.takeInternalMacroMask() != 0);    // host still notified

    // a note in matrix mode is instant too
    e.triggerNote(61, 1);
    e.tick(0.001f);
    CHECK(approx(e.macroValue(0), 0.25f));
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

// D9/#4: autonomous X/Y cursor - continuous curved flight (spin = deg/s turn
// rate), hard bounces inside [0,1], inertia swings the speed after each bounce
// (+ decays, - grows) without ever sticking, clamps hold, standby free when OFF.
static void testAutoBall()
{
    State st = makeDefaultState();
    st.snapshotActive = 0;
    for (int i = 0; i < 4; ++i) {
        st.snapshotActive |= 1u << i;
        for (int m = 0; m < kMaxMacros; ++m)
            st.snapshots[i].values[m] = 0.f;
    }
    st.snapshots[0].x = 0.f; st.snapshots[0].y = 0.f; st.snapshots[0].values[0] = 1.f;
    st.snapshots[1].x = 1.f; st.snapshots[1].y = 0.f; st.snapshots[1].values[0] = 0.2f;
    st.snapshots[2].x = 0.f; st.snapshots[2].y = 1.f; st.snapshots[2].values[0] = 0.4f;
    st.snapshots[3].x = 1.f; st.snapshots[3].y = 1.f; st.snapshots[3].values[0] = 0.6f;
    st.morphX = 0.5f; st.morphY = 0.5f;
    st.settings.smoothingMs = 0.f;

    // straight horizontal flight with hard bounces, spin 0, inertia 0
    Engine e;
    Settings a = st.settings;
    a.autoMorphOn = true;
    a.autoSpeed = 1.f;
    a.autoInertia = 0.f;
    a.autoSpin = 0.f;
    st.settings = a;
    e.init(st);
    const float x0 = e.morphX();
    for (int i = 0; i < 200; ++i) e.tick(0.001f);
    CHECK(e.morphX() > x0);                        // it moves
    CHECK(approx(e.morphX() - x0, 0.2f, 1e-3f));   // constant speed: 1 u/s * 0.2 s
    bool hitWall = false;
    for (int i = 0; i < 3000; ++i) {
        e.tick(0.001f);
        const float x = e.morphX(), y = e.morphY();
        if (x < -1e-5f || x > 1.00001f || y < -1e-5f || y > 1.00001f) {
            CHECK(false);                          // never escapes the field
            break;
        }
        if (x >= 0.999f)
            hitWall = true;
    }
    CHECK(hitWall);
    CHECK(approx(e.morphY(), 0.5f, 1e-3f));        // spin 0 keeps the axis

    // macros follow the surface cursor in Free view
    bindRow(e, 0, 0, 0);
    State s; float outs[kMaxOuts];
    e.readMirror(s, outs);
    CHECK(outs[0] >= 0.f && outs[0] <= 1.f);

    // #4: spin is a continuous turn rate - the path curves WITHOUT any bounce.
    // 90 deg/s at 0.25 u/s for 0.5 s turns the heading 45 deg (radius ~0.16):
    // still inside the field, off the y=0.5 axis, shorter x than straight flight.
    Settings spin = a;
    spin.autoSpeed = 0.25f;
    spin.autoSpin = 90.f;
    Engine es;
    st.settings = spin;
    es.init(st);
    for (int i = 0; i < 500; ++i) es.tick(0.001f);
    CHECK(es.morphY() > 0.53f);                    // positive spin bends up (CCW)
    CHECK(es.morphX() > 0.55f && es.morphX() < 0.62f);
    Settings spinNeg = spin;
    spinNeg.autoSpin = -90.f;
    st.settings = spinNeg;
    es.init(st);                                   // init() = full reset, reuse the engine
    for (int i = 0; i < 500; ++i) es.tick(0.001f);
    CHECK(es.morphY() < 0.47f);                    // negative bends the other way

    // #4: inertia +1 - after the bounce the speed gradually decays, then
    // recovers towards autoSpeed. Speed 0.5: first bounce at t=1 s, the next
    // wall is still >1 s away, so the dip and the recovery are both observable.
    Settings heavy = a;
    heavy.autoSpeed = 0.5f;
    heavy.autoInertia = 1.f;
    st.settings = heavy;
    es.init(st);
    float minStep = 1.f, lateStep = 0.f, prevX = es.morphX();
    bool wallReached = false;
    for (int i = 0; i < 3000; ++i) {
        es.tick(0.001f);
        const float x = es.morphX();
        const float step = std::fabs(x - prevX);
        prevX = x;
        if (x >= 0.999f) wallReached = true;
        if (wallReached && i >= 1000 && i <= 2400 && x < 0.999f && step < minStep)
            minStep = step;                        // off-wall ticks only: the clamp
        if (i >= 2600) lateStep = step;            // tick itself is a truncated step
    }
    CHECK(wallReached);
    CHECK(minStep < 0.8f * 0.5f * 0.001f);         // visible gradual decay
    CHECK(lateStep > 0.85f * 0.5f * 0.001f);       // speed recovers

    // #4: inertia -1 - the bounce gradually speeds the cursor up instead.
    Settings lively = heavy;
    lively.autoInertia = -1.f;
    st.settings = lively;
    es.init(st);
    float maxStep = 0.f;
    prevX = es.morphX();
    wallReached = false;
    for (int i = 0; i < 3000; ++i) {
        es.tick(0.001f);
        const float x = es.morphX();
        const float step = std::fabs(x - prevX);
        prevX = x;
        if (x >= 0.999f) wallReached = true;
        if (wallReached && i >= 1000 && i <= 2400 && step > maxStep)
            maxStep = step;
    }
    CHECK(wallReached);
    CHECK(maxStep > 1.1f * 0.5f * 0.001f);         // visible gradual growth

    // #4: at max inertia the cursor NEVER sticks - 20 s of flight at speed 2
    // keeps bouncing and still moves at the end.
    st.settings = heavy;
    st.settings.autoSpeed = 2.f;
    es.init(st);
    int bounces = 0;
    bool atWall = false;
    prevX = es.morphX();
    float lastStep = 0.f, minX = 1.f, maxX = 0.f;
    for (int i = 0; i < 20000; ++i) {
        es.tick(0.001f);
        const float x = es.morphX();
        lastStep = std::fabs(x - prevX);
        prevX = x;
        if (x < minX) minX = x;
        if (x > maxX) maxX = x;
        const bool wall = x <= 0.001f || x >= 0.999f;
        if (wall && !atWall) ++bounces;
        atWall = wall;
    }
    CHECK(minX >= -1e-5f && maxX <= 1.00001f);
    CHECK(bounces >= 15);
    CHECK(lastStep > 0.2f * 2.f * 0.001f);         // still cruising, not stuck

    // clamps: speed 0.05..2, inertia -1..1, spin -360..360
    Settings soft = a;
    soft.autoInertia = 2.f;      // -> 1
    soft.autoSpeed = 99.f;       // -> 2
    soft.autoSpin = -900.f;      // -> -360
    setSettings(e, soft);
    e.readMirror(s, outs);
    CHECK(approx(s.settings.autoInertia, 1.f));
    CHECK(approx(s.settings.autoSpeed, 2.f));
    CHECK(approx(s.settings.autoSpin, -360.f));
    for (int i = 0; i < 500; ++i) {
        e.tick(0.002f);
        CHECK(e.morphX() >= -1e-4f && e.morphX() <= 1.0001f);
        CHECK(e.morphY() >= -1e-4f && e.morphY() <= 1.0001f);
    }
    Settings neg = soft;
    neg.autoInertia = -2.f;      // -> -1
    setSettings(e, neg);
    e.readMirror(s, outs);
    CHECK(approx(s.settings.autoInertia, -1.f));

    // matrix view: the marker moves, macros are not morphed by the cursor (D5)
    Engine em;
    State sm = st;
    sm.settings = a;
    sm.settings.morphView = 1;
    em.init(sm);
    const float xBefore = em.morphX();
    for (int i = 0; i < 200; ++i) em.tick(0.001f);
    CHECK(em.morphX() > xBefore);
    CHECK(approx(em.macroValue(0), 0.f));          // cursor never morphs macros here

    // OFF = standby: no work, nothing sent
    Settings off = sm.settings;
    off.autoMorphOn = false;
    setSettings(em, off);
    em.tick(0.001f);
    em.takeOutChangedMask();
    const float xHeld = em.morphX();
    for (int i = 0; i < 100; ++i) em.tick(0.001f);
    CHECK(approx(em.morphX(), xHeld, 1e-6f));
    CHECK(em.takeOutChangedMask() == 0);

    // manual cursor drag repositions the ball instead of fighting it (D9)
    Engine ed;
    State sd = st;
    sd.settings = a;
    sd.settings.autoSpeed = 0.05f;   // tiny steps so the drag target stays visible
    ed.init(sd);
    ed.setMorphXInput(0.11f);
    ed.setMorphYInput(0.12f);
    ed.tick(0.001f);
    CHECK(approx(ed.morphX(), 0.11f, 1e-2f));
    CHECK(approx(ed.morphY(), 0.12f, 1e-2f));
}

// v5: LED masks + auto settings roundtrip (physical units, #4); min/max are
// gone for good.
static void testSerialization()
{
    Engine e;
    e.init(makeDefaultState());
    setSmoothing(e, 25.f);
    e.setMacroInput(0, 0.42f);
    e.pushCommand(cmd(CmdType::AddSnapshot));
    bindRow(e, 0, 0, 2);
    bindRow(e, 0, 1, 1);
    Command c = cmd(CmdType::SetCurvePoints);
    c.a = 0; c.b = 0; c.ptCount = 3;
    c.pts[0] = { 0.f, 0.15f };
    c.pts[1] = { 0.4f, 0.6f };
    c.pts[2] = { 1.f, 0.95f };
    e.pushCommand(c);
    Command p = cmd(CmdType::SetSnapshotPos);
    p.a = 0; p.x = 0.1f; p.y = 0.9f;
    e.pushCommand(p);
    State cur; float curOuts[kMaxOuts];
    CHECK(e.readMirror(cur, curOuts));
    Settings st = cur.settings;
    st.autoMorphOn = true;
    st.autoSpeed = 0.8f;
    st.autoInertia = -0.6f;
    st.autoSpin = -45.f;
    setSettings(e, st);
    e.tick(0.001f);

    State s; float outs[kMaxOuts];
    CHECK(e.readMirror(s, outs));
    const auto tree = persistence::stateToTree(s);
    CHECK(static_cast<int>(tree.getProperty("version", 0)) == persistence::kStateVersion);
    State loaded;
    CHECK(persistence::treeToState(tree, loaded));
    CHECK(loaded.macroActive == s.macroActive);
    CHECK(loaded.snapshotActive == s.snapshotActive);
    CHECK(loaded.outActive == s.outActive);
    CHECK(approx(loaded.macros[0], s.macros[0]));
    CHECK(approx(loaded.settings.smoothingMs, 25.f));
    CHECK(loaded.assignCount[0] == kMaxAssignments);
    CHECK(loaded.assigns[0][0].out == 2);
    CHECK(loaded.assigns[0][0].active);
    CHECK(loaded.assigns[0][1].active);
    CHECK(!loaded.assigns[0][2].active);
    CHECK(loaded.assigns[0][0].curve == CurveCustom);
    CHECK(loaded.assigns[0][0].pointCount == 3);
    CHECK(approx(loaded.assigns[0][0].points[0].y, 0.15f));
    CHECK(approx(loaded.assigns[0][0].points[2].y, 0.95f));
    CHECK(approx(loaded.snapshots[4].values[0], s.snapshots[4].values[0]));
    CHECK(approx(loaded.snapshots[0].x, 0.1f));
    CHECK(approx(loaded.snapshots[0].y, 0.9f));
    CHECK(loaded.settings.gridDivisions == 12);
    CHECK(loaded.settings.gridSnap == true);
    CHECK(loaded.settings.autoMorphOn);
    CHECK(approx(loaded.settings.autoSpeed, 0.8f));
    CHECK(approx(loaded.settings.autoInertia, -0.6f));
    CHECK(approx(loaded.settings.autoSpin, -45.f));
    CHECK(approx(loaded.morphX, s.morphX));
    CHECK(approx(loaded.morphY, s.morphY));

    // min/max really are gone from the tree
    auto item = tree.getChildWithName("Assignments").getChild(0).getChild(0);
    CHECK(!item.hasProperty("min"));
    CHECK(!item.hasProperty("max"));

    // version guard: unknown / future versions are refused
    auto bad = tree;
    bad.setProperty("version", 99, nullptr);
    State untouched = makeDefaultState();
    CHECK(!persistence::treeToState(bad, untouched));
}

// D6/#4: v1-v4 files carry pre-v5 semantics -> refused, caller keeps defaults.
static void testLegacyVersionsRefused()
{
    State out = makeDefaultState();
    for (int v = 1; v <= 4; ++v) {
        juce::ValueTree old("Bimbieras");
        old.setProperty("version", v, nullptr);
        juce::ValueTree macros("Macros");
        macros.setProperty("activeMask", 0xF, nullptr);
        old.addChild(macros, -1, nullptr);
        juce::ValueTree assigns("Assignments");
        juce::ValueTree perMacro("A");
        perMacro.setProperty("i", 0, nullptr);
        perMacro.setProperty("count", 1, nullptr);
        juce::ValueTree item("a");
        item.setProperty("out", 3, nullptr);
        item.setProperty("min", 0.2, nullptr);
        item.setProperty("max", 0.9, nullptr);
        perMacro.addChild(item, -1, nullptr);
        assigns.addChild(perMacro, -1, nullptr);
        old.addChild(assigns, -1, nullptr);

        out = makeDefaultState();
        CHECK(!persistence::treeToState(old, out));   // refused -> default state
        CHECK(out.macroActive == 0b11u);
        CHECK(out.assigns[0][0].out == 0);
        CHECK(!out.assigns[0][0].active);
    }

    // garbage / missing version
    juce::ValueTree empty("Bimbieras");
    CHECK(!persistence::treeToState(empty, out));
    CHECK(!persistence::treeToState(juce::ValueTree("Other"), out));

    // v5 without optional children still loads the defaults around them
    juce::ValueTree v5("Bimbieras");
    v5.setProperty("version", persistence::kStateVersion, nullptr);
    State partial;
    CHECK(persistence::treeToState(v5, partial));
    CHECK(partial.assignCount[0] == kMaxAssignments);
    CHECK(partial.outActive == lowMask<uint64_t>(kInitialOuts));
    CHECK(partial.settings.autoMorphOn == false);
}

static void testRingOverflow()
{
    Engine e;
    e.init(makeDefaultState());
    int accepted = 0;
    for (int i = 0; i < 2000; ++i)
        if (e.pushCommand(cmd(CmdType::SetArmScene)))
            ++accepted;
    CHECK(accepted < 2000);          // ring bounded, drops instead of corrupting
    e.tick(0.001f);
    State s; float outs[kMaxOuts];
    CHECK(e.readMirror(s, outs));
    CHECK(activeCount(s.macroActive) == 2);
}

// ---- Curve preset bank (PLAN.md E3, D8 + R10 decisions) ----
static void testCurvePresetBank()
{
    const juce::File file = juce::File::getSpecialLocation(juce::File::tempDirectory)
                                .getChildFile("bimbieras-preset-test.bin");
    file.deleteFile();

    CurvePresets bank(file);
    CHECK(bank.load());                       // missing file = empty bank, no error
    CHECK(bank.numEntries() == 0);
    CHECK(bank.file() == file);

    CurvePoint lin[2] = { { 0.f, 0.f }, { 1.f, 1.f } };
    // Endpoint X is welded to 0/1 by the bank; the free Y (D7) must survive.
    CurvePoint inv[2] = { { 0.4f, 0.9f }, { 0.6f, 0.1f } };
    CHECK(!bank.addOrReplace("", lin, 2));
    CHECK(!bank.addOrReplace("Bad", lin, 1));
    CHECK(!bank.addOrReplace("Bad", nullptr, 2));
    CHECK(bank.entry(0) == nullptr);
    CHECK(bank.entry(-1) == nullptr);

    CHECK(bank.addOrReplace("Linear", lin, 2));
    CHECK(bank.addOrReplace("Inverted", inv, 2));
    CHECK(bank.numEntries() == 2);

    CurvePresets reloaded(file);
    CHECK(reloaded.load());
    CHECK(reloaded.numEntries() == 2);
    const auto* e0 = reloaded.entry(0);
    CHECK(e0 != nullptr && e0->name == "Linear" && e0->count == 2);
    const auto* e1 = reloaded.entry(1);
    CHECK(e1 != nullptr);
    if (e1 != nullptr) {
        CHECK(approx(e1->pts[0].x, 0.f));
        CHECK(approx(e1->pts[0].y, 0.9f));
        CHECK(approx(e1->pts[1].x, 1.f));
        CHECK(approx(e1->pts[1].y, 0.1f));
    }
    CHECK(reloaded.indexOf("linear") == 0);   // lookup ignores case
    CHECK(reloaded.indexOf("nope") == -1);

    // R10-Q1: an existing name overwrites in place instead of adding an entry.
    CurvePoint steep[3] = { { 0.f, 0.f }, { 0.5f, 1.f }, { 1.f, 0.2f } };
    CHECK(reloaded.addOrReplace("LINEAR", steep, 3));
    CHECK(reloaded.numEntries() == 2);
    const auto* over = reloaded.entry(0);
    CHECK(over != nullptr && over->count == 3 && approx(over->pts[2].y, 0.2f));
    CHECK(reloaded.entry(1) != nullptr && reloaded.entry(1)->name == "Inverted");

    // Cap (D8): a new name past 99 is refused, the bank keeps what it had.
    for (int i = 0; i < CurvePresets::kMaxEntries - 2; ++i)
        CHECK(reloaded.addOrReplace("P" + juce::String(i), lin, 2));
    CHECK(reloaded.numEntries() == CurvePresets::kMaxEntries);
    CHECK(reloaded.isFull());
    CHECK(!reloaded.addOrReplace("Overflow", lin, 2));
    CHECK(reloaded.addOrReplace("linear", lin, 2));   // overwrite is allowed when full

    CurvePresets afterFull(file);
    CHECK(afterFull.load());
    CHECK(afterFull.numEntries() == CurvePresets::kMaxEntries);

    // R10-Q2: a delete is immediate and persisted.
    CHECK(!afterFull.removeAt(-1));
    CHECK(!afterFull.removeAt(afterFull.numEntries()));
    CHECK(afterFull.removeAt(0));
    CHECK(afterFull.numEntries() == CurvePresets::kMaxEntries - 1);
    CurvePresets afterDelete(file);
    CHECK(afterDelete.load());
    CHECK(afterDelete.numEntries() == CurvePresets::kMaxEntries - 1);

    // Garbage in the bank file must not wipe the in-memory contents.
    const char* garbage = "this is not a Bimbieras preset container";
    file.replaceWithData(garbage, std::strlen(garbage));
    CHECK(!afterDelete.load());
    CHECK(afterDelete.numEntries() == CurvePresets::kMaxEntries - 1);

    // A stored entry with a broken name/point count is skipped, not indexed into.
    {
        juce::ValueTree root("CurvePresets");
        root.setProperty("version", 1, nullptr);
        juce::ValueTree broken("P");
        broken.setProperty("name", "Broken", nullptr);
        broken.setProperty("n", 0, nullptr);
        root.addChild(broken, -1, nullptr);
        juce::ValueTree unnamed("P");
        unnamed.setProperty("name", "   ", nullptr);
        unnamed.setProperty("n", 2, nullptr);
        root.addChild(unnamed, -1, nullptr);
        juce::ValueTree good("P");
        good.setProperty("name", "Good", nullptr);
        good.setProperty("n", 2, nullptr);
        juce::Array<juce::var> pts;
        pts.add(0.5); pts.add(1.0);      // endpoint X gets welded to 0, Y survives
        pts.add(1.0); pts.add(0.0);
        good.setProperty("pts", juce::var(pts), nullptr);
        root.addChild(good, -1, nullptr);

        juce::MemoryOutputStream body;
        root.writeToStream(body);
        juce::MemoryOutputStream packed;
        packed.write("BRPS", 4);                       // CurvePresets container magic
        packed.writeInt(static_cast<int>(body.getDataSize()));
        packed.write(body.getData(), static_cast<size_t>(body.getDataSize()));
        CHECK(file.replaceWithData(packed.getData(), packed.getDataSize()));

        CurvePresets mixed(file);
        CHECK(mixed.load());
        CHECK(mixed.numEntries() == 1);
        CHECK(mixed.indexOf("Broken") == -1);
        const auto* g = mixed.entry(0);
        CHECK(g != nullptr && g->name == "Good" && g->count == 2);
        if (g != nullptr) {
            CHECK(approx(g->pts[0].x, 0.f));
            CHECK(approx(g->pts[0].y, 1.f));
            CHECK(approx(g->pts[1].x, 1.f));
            CHECK(approx(g->pts[1].y, 0.f));
        }
    }

    file.deleteFile();
}

int main()
{
    testDefaultState();
    testMappingSumClamp();
    testInvertedCurve();
    testFreezeSemantics();
    testEmissionContract();
    testCurves();
    testSnapshots();
    testFader();
    testScenes();
    testNoteMorph();
    testNoteStack();
    testMorphSurface();
    testCurvePoints();
    testCurveBoundarySnap();
    testSmoothingAndStandby();
    testSmoothing3s();
    testRealtimeMacroFaderRecall();
    testCapacities();
    testRemovalKeepsRows();
    testOutReveal();
    testOut60();
    testOutCount();
    testMatrixView();
    testModeTransitionGlide();
    testAbSurfaceTakeover();
    testMatrixInstantRecall();
    testArmedScene();
    testAutoBall();
    testSerialization();
    testLegacyVersionsRefused();
    testRingOverflow();
    testCurvePresetBank();

    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
