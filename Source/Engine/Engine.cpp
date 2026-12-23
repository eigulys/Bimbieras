#include "Engine.h"
#include "Curve.h"

#include <cmath>
#include <cstring>

namespace bimbieras {

static int lowestBit64Local(uint64_t& mask)
{
    int idx = 0;
    while ((mask & 1ull) == 0) { mask >>= 1; ++idx; }
    mask >>= 1;
    return idx;
}

// Rows bound to a point that disappeared: LED off + fall back to A1, curve
// data kept (re-growing the point list must not lose edited shapes).
static void orphanRows(State& st, uint64_t removed)
{
    for (int m = 0; m < kMaxMacros; ++m)
        for (int k = 0; k < st.assignCount[m]; ++k) {
            Assignment& a = st.assigns[m][k];
            if (a.out >= 0 && a.out < kMaxOuts && (removed & (1ull << a.out))) {
                a.active = false;
                a.out = 0;
            }
        }
}

State makeDefaultState()
{
    State s;
    s.macroActive = 0b11;   // M1 + M2 active at start (D2)
    for (int m = 0; m < kMaxMacros; ++m) {
        // 12 always-visible rows, pre-bound to A1..A12, all inactive (D2).
        s.assignCount[m] = kMaxAssignments;
        for (int k = 0; k < kMaxAssignments; ++k) {
            Assignment a;
            a.out = k;
            a.curve = CurveLinear;
            a.pointCount = 0;
            a.active = false;
            s.assigns[m][k] = a;
        }
    }
    for (int i = 0; i < kInitialSnapshots; ++i) {
        s.snapshotActive |= 1u << i;   // all start at identical macro positions (R3-Q5)
        defaultSnapshotPos(i, s.snapshots[i].x, s.snapshots[i].y);
    }
    s.outActive = lowMask<uint64_t>(kInitialOuts);   // sequential: A1..A12 (D13)
    s.aSlot = 0;
    s.bSlot = 1;
    s.fader = 0.f;
    return s;
}

// A fresh baseline never emits: FL keeps whatever the target already holds and
// only the next real change moves it (#8 - assigning must not jump the knob).
void Engine::resetOutBaselines()
{
    for (int i = 0; i < kMaxOuts; ++i)
        lastSent_[i] = kOutNoBaseline;
    outChangedMask_.store(0, std::memory_order_relaxed);
}

void Engine::init(const State& s)
{
    state_ = s;
    for (int i = 0; i < kMaxOuts; ++i)
        outVals_[i] = 0.f;
    resetOutBaselines();
    morphTargetX_ = s.morphX;
    morphTargetY_ = s.morphY;
    morphGlide_ = false;
    modeGlideActive_ = false;
    drive_ = Drive::None;
    ballX_ = s.morphX;
    ballY_ = s.morphY;
    ballDirX_ = 1.f;
    ballDirY_ = 0.f;
    ballSpeed_ = ballSpeedTarget_ = s.settings.autoSpeed;
    firstTick_ = true;
    mirrorDirty_ = true;
    noteMorphActive_ = false;
    noteStackSize_ = 0;
    surface_.rebuild(state_);
    internalMacroMask_.store(0, std::memory_order_relaxed);
    inputMask_.store(0, std::memory_order_relaxed);
    for (int i = 0; i < kNoteRingSize; ++i)
        noteOnRing_[i].store(0, std::memory_order_relaxed);
    noteOnWrite_.store(0, std::memory_order_relaxed);
    noteOnRead_.store(0, std::memory_order_relaxed);
    noteOffMask_[0].store(0, std::memory_order_relaxed);
    noteOffMask_[1].store(0, std::memory_order_relaxed);
    ringHead_.store(0, std::memory_order_relaxed);
    ringTail_.store(0, std::memory_order_relaxed);
    pendingFull_.ready.store(false, std::memory_order_relaxed);
    flushFlag_.store(false, std::memory_order_relaxed);
    publishMirror();
}

void Engine::setMacroInput(int i, float v)
{
    if (i < 0 || i >= kMaxMacros)
        return;
    macroInput_[i].store(clamp01(v), std::memory_order_relaxed);
    inputMask_.fetch_or(1u << i, std::memory_order_acq_rel);
}

void Engine::setFaderInput(float v)
{
    faderInput_.store(clamp01(v), std::memory_order_relaxed);
    inputMask_.fetch_or(1u << 10, std::memory_order_acq_rel);
}

void Engine::setMorphXInput(float v)
{
    morphXInput_.store(clamp01(v), std::memory_order_relaxed);
    inputMask_.fetch_or(1u << 11, std::memory_order_acq_rel);
}

void Engine::setMorphYInput(float v)
{
    morphYInput_.store(clamp01(v), std::memory_order_relaxed);
    inputMask_.fetch_or(1u << 12, std::memory_order_acq_rel);
}

void Engine::setSceneInput(bool isA, int slot)
{
    if (slot < 0 || slot >= kMaxSnapshots)
        return;
    if (isA) {
        sceneAInput_.store(slot, std::memory_order_relaxed);
        inputMask_.fetch_or(1u << 13, std::memory_order_acq_rel);
    } else {
        sceneBInput_.store(slot, std::memory_order_relaxed);
        inputMask_.fetch_or(1u << 14, std::memory_order_acq_rel);
    }
}

void Engine::triggerNote(int note, int vel127)
{
    // MPSC ring: the consumer stops at the first empty slot, so claim-then-
    // write ordering is preserved without locks (notes are never reordered).
    const uint32_t idx = noteOnWrite_.fetch_add(1, std::memory_order_relaxed)
                         & (kNoteRingSize - 1);
    const uint64_t ev = static_cast<uint64_t>(static_cast<uint32_t>(note + 1000))
                      | (static_cast<uint64_t>(static_cast<uint32_t>(vel127 & 0xFF)) << 32);
    noteOnRing_[idx].store(ev, std::memory_order_release);
}

void Engine::releaseNote(int note)
{
    if (note < 0 || note > 127)
        return;
    noteOffMask_[note >> 6].fetch_or(1ull << (note & 63), std::memory_order_acq_rel);
}

void Engine::pushNoteStack(int note, int vel)
{
    if (noteStackSize_ >= kMaxNoteStack) {   // cap: drop the oldest held note
        for (int i = 1; i < kMaxNoteStack; ++i)
            noteStack_[i - 1] = noteStack_[i];
        --noteStackSize_;
    }
    noteStack_[noteStackSize_].note = note;
    noteStack_[noteStackSize_].vel = vel;
    ++noteStackSize_;
}

bool Engine::removeNoteStack(int note)
{
    for (int i = noteStackSize_ - 1; i >= 0; --i) {
        if (noteStack_[i].note != note)
            continue;
        const bool wasTop = (i == noteStackSize_ - 1);
        for (int j = i; j < noteStackSize_ - 1; ++j)
            noteStack_[j] = noteStack_[j + 1];
        --noteStackSize_;
        return wasTop;
    }
    return false;
}

bool Engine::pushCommand(const Command& c)
{
    const uint32_t h = ringHead_.load(std::memory_order_relaxed);
    const uint32_t next = (h + 1) & (kCommandRingSize - 1);
    if (next == ringTail_.load(std::memory_order_acquire))
        return false;   // full: drop (GUI resyncs from the mirror)
    ring_[h] = c;
    ringHead_.store(next, std::memory_order_release);
    return true;
}

void Engine::requestFullState(const State& s)
{
    if (pendingFull_.ready.load(std::memory_order_acquire))
        return;   // previous load not consumed yet
    pendingFull_.s = s;
    pendingFull_.ready.store(true, std::memory_order_release);
}

void Engine::requestFlush()
{
    flushFlag_.store(true, std::memory_order_release);
}

void Engine::applyFader()
{
    const bool aOk = state_.aSlot >= 0 && state_.aSlot < kMaxSnapshots
                     && (state_.snapshotActive & (1u << state_.aSlot));
    const bool bOk = state_.bSlot >= 0 && state_.bSlot < kMaxSnapshots
                     && (state_.snapshotActive & (1u << state_.bSlot));
    if (!aOk || !bOk)
        return;
    const float t = state_.fader;
    const Snapshot& a = state_.snapshots[state_.aSlot];
    const Snapshot& b = state_.snapshots[state_.bSlot];
    float target[kMaxMacros];
    for (int i = 0; i < kMaxMacros; ++i)
        target[i] = a.values[i] + (b.values[i] - a.values[i]) * t;
    writeMacros(target, Drive::AB);   // A/B takeover glides, steady state real-time (#7)
}

// R2-Q6: a scene is inactive only when its fader weight is 0. Loading an
// inactive scene just prepares it; loading an active one jumps instantly
// (proportional to weight when the fader is mid-way).
void Engine::loadScene(bool isA, int slot)
{
    if (slot < 0 || slot >= kMaxSnapshots || (state_.snapshotActive & (1u << slot)) == 0)
        return;
    if (isA) {
        if (state_.aSlot == slot)
            return;
        state_.aSlot = slot;
        if (state_.fader < 1.f)
            applyFader();
    } else {
        if (state_.bSlot == slot)
            return;
        state_.bSlot = slot;
        if (state_.fader > 0.f)
            applyFader();
    }
}

bool Engine::surfaceValues(float x, float y, float out[kMaxMacros]) const
{
    if (activeCount(state_.snapshotActive) == 0)
        return false;
    int slots[3];
    float w[3];
    const int n = surface_.evaluate(x, y, slots, w);
    if (n == 0)
        return false;
    for (int m = 0; m < kMaxMacros; ++m) {
        float v = 0.f;
        for (int j = 0; j < n; ++j)
            v += w[j] * state_.snapshots[slots[j]].values[m];
        out[m] = clamp01(v);
    }
    return true;
}

void Engine::evaluateSurface()
{
    float target[kMaxMacros];
    if (surfaceValues(state_.morphX, state_.morphY, target))
        writeMacros(target, Drive::Surface);
}

// Central macro writer (#7). A different drive source taking over glides from
// the current effective values to its target over smoothingMs; while a glide
// runs the owning source retargets it (chases a moving fader/cursor) and the
// timing is kept, so steady-state control stays real-time once it settles.
// The same source with no glide writes instantly. Knobs never use this path.
void Engine::writeMacros(const float target[kMaxMacros], Drive src)
{
    const bool takeover = (drive_ != src);
    drive_ = src;
    if (modeGlideActive_) {
        std::memcpy(modeGlideTo_, target, sizeof(modeGlideTo_));   // retarget, keep timing
        return;
    }
    if (takeover && state_.settings.smoothingMs > 0.f) {
        float maxDelta = 0.f;
        for (int m = 0; m < kMaxMacros; ++m) {
            const float d = std::fabs(target[m] - state_.macros[m]);
            if (d > maxDelta)
                maxDelta = d;
        }
        if (maxDelta >= kSmoothEps) {
            noteMorphActive_ = false;
            std::memcpy(modeGlideFrom_, state_.macros, sizeof(modeGlideFrom_));
            std::memcpy(modeGlideTo_, target, sizeof(modeGlideTo_));
            modeGlideElapsed_ = 0.f;
            modeGlideDuration_ = state_.settings.smoothingMs;
            modeGlideActive_ = true;
            return;
        }
    }
    std::memcpy(state_.macros, target, sizeof(state_.macros));
    internalMacroMask_.fetch_or(state_.macroActive, std::memory_order_acq_rel);
}

// #7: mode transition (Matrix->Free view switch, Auto ON in Free). Glides the
// macros from their current effective values to the surface evaluation at the
// cursor over smoothingMs; instant when smoothing is 0, skipped when already
// at the target (so the ball starts without delay). The mode switch owns the
// macros: a running note morph is dropped.
void Engine::startModeGlide()
{
    float target[kMaxMacros];
    if (!surfaceValues(state_.morphX, state_.morphY, target))
        return;
    drive_ = Drive::Surface;
    float maxDelta = 0.f;
    for (int m = 0; m < kMaxMacros; ++m) {
        const float d = std::fabs(target[m] - state_.macros[m]);
        if (d > maxDelta)
            maxDelta = d;
    }
    if (maxDelta < kSmoothEps)
        return;
    noteMorphActive_ = false;
    if (state_.settings.smoothingMs <= 0.f) {
        std::memcpy(state_.macros, target, sizeof(state_.macros));
        internalMacroMask_.fetch_or(state_.macroActive, std::memory_order_acq_rel);
        return;
    }
    std::memcpy(modeGlideFrom_, state_.macros, sizeof(modeGlideFrom_));
    std::memcpy(modeGlideTo_, target, sizeof(modeGlideTo_));
    modeGlideElapsed_ = 0.f;
    modeGlideDuration_ = state_.settings.smoothingMs;
    modeGlideActive_ = true;
}

// Real-time takeover (macro knob / fader / scene / cursor drag): finish the
// transition instantly, then the direct write wins the same tick.
void Engine::cancelModeGlide()
{
    if (!modeGlideActive_)
        return;
    std::memcpy(state_.macros, modeGlideTo_, sizeof(state_.macros));
    internalMacroMask_.fetch_or(state_.macroActive, std::memory_order_acq_rel);
    modeGlideActive_ = false;
}

// Note-on -> morph into that note's snapshot (D4). Duration: velocity->time
// maps 127 -> minTimeMs .. 1 -> maxTimeMs; otherwise MorphTime. In Matrix view
// every recall is instant (D5). An armed Load A/B consumes the note instead.
void Engine::startNoteMorph(int note, int vel)
{
    const int slot = note - state_.settings.baseNote;
    if (slot < 0 || slot >= kMaxSnapshots || (state_.snapshotActive & (1u << slot)) == 0)
        return;
    cancelMorphGlide();
    modeGlideActive_ = false;   // note morph hands over from the current values (#7)
    drive_ = Drive::Note;
    if (state_.armedScene >= 0) {
        loadScene(state_.armedScene == 0, slot);
        state_.armedScene = -1;
        return;
    }
    std::memcpy(noteMorphFrom_, state_.macros, sizeof(noteMorphFrom_));
    noteMorphTarget_ = slot;
    noteMorphElapsed_ = 0.f;
    const Settings& st = state_.settings;
    if (st.morphView == 1) {
        noteMorphDuration_ = 0.f;
    } else if (st.velocityMode) {
        const int v = vel < 1 ? 1 : (vel > 127 ? 127 : vel);
        noteMorphDuration_ = st.maxTimeMs
            + (st.minTimeMs - st.maxTimeMs) * (static_cast<float>(v - 1) / 126.f);
    } else {
        noteMorphDuration_ = st.morphTimeMs;
    }
    if (noteMorphDuration_ <= 0.f) {   // instant: Matrix recall (D5)
        std::memcpy(state_.macros, state_.snapshots[slot].values, sizeof(state_.macros));
        internalMacroMask_.fetch_or(state_.macroActive, std::memory_order_acq_rel);
        noteMorphActive_ = false;
        return;
    }
    noteMorphActive_ = true;
}

void Engine::applyCommand(const Command& c)
{
    switch (c.type) {
        case CmdType::SetFaderAB: {
            if (c.a >= 0)
                loadScene(true, c.a);
            if (c.b >= 0)
                loadScene(false, c.b);
            state_.armedScene = -1;   // a load consumes the armed state
            break;
        }
        case CmdType::SetArmScene: {
            state_.armedScene = (c.a >= -1 && c.a <= 1) ? c.a : -1;
            break;
        }
        case CmdType::SetMacroActive: {
            // D2: the mask bit only. Assignments and FL links survive both ways
            // (no FHD_KillIntCtrl, no curve cleanup).
            const int i = c.a;
            if (i >= 0 && i < kMaxMacros) {
                if (c.x != 0.f)
                    state_.macroActive |= 1u << i;
                else
                    state_.macroActive &= ~(1u << i);
            }
            break;
        }
        case CmdType::AddSnapshot: {
            const int i = firstFreeSlot(state_.snapshotActive, kMaxSnapshots);
            if (i >= 0) {
                defaultSnapshotPos(activeCount(state_.snapshotActive),
                                   state_.snapshots[i].x, state_.snapshots[i].y);
                state_.snapshotActive |= 1u << i;
                std::memcpy(state_.snapshots[i].values, state_.macros, sizeof(state_.macros));
                surface_.rebuild(state_);
                modeGlideActive_ = false;   // structural edit re-evaluates instantly (#7)
                if (state_.settings.morphView == 0)
                    evaluateSurface();   // matrix layout ignores stored x/y (D5)
            }
            break;
        }
        case CmdType::RemoveSnapshot: {
            const int i = c.a;
            if (i >= 0 && i < kMaxSnapshots && (state_.snapshotActive & (1u << i))) {
                state_.snapshotActive &= ~(1u << i);
                if (state_.aSlot == i)
                    state_.aSlot = firstActiveSlot(state_.snapshotActive, kMaxSnapshots);
                if (state_.bSlot == i)
                    state_.bSlot = firstActiveSlot(state_.snapshotActive, kMaxSnapshots);
                surface_.rebuild(state_);
                modeGlideActive_ = false;   // structural edit re-evaluates instantly (#7)
                if (state_.settings.morphView == 0)
                    evaluateSurface();
            }
            break;
        }
        case CmdType::CaptureSnapshot: {
            const int i = c.a;
            if (i >= 0 && i < kMaxSnapshots && (state_.snapshotActive & (1u << i)))
                std::memcpy(state_.snapshots[i].values, state_.macros, sizeof(state_.macros));
            break;
        }
        case CmdType::RecallSnapshot: {
            // Selecting a snapshot morphs the macros into it (smoothstep over
            // MorphTime, same mechanism as note-triggered morph); Matrix is
            // instant (D5).
            const int i = c.a;
            if (i >= 0 && i < kMaxSnapshots && (state_.snapshotActive & (1u << i))) {
                cancelMorphGlide();
                modeGlideActive_ = false;   // recall hands over from current values (#7)
                drive_ = Drive::Note;
                std::memcpy(noteMorphFrom_, state_.macros, sizeof(noteMorphFrom_));
                noteMorphTarget_ = i;
                noteMorphElapsed_ = 0.f;
                noteMorphDuration_ =
                    (state_.settings.morphView == 1) ? 0.f : state_.settings.morphTimeMs;
                if (noteMorphDuration_ <= 0.f) {
                    std::memcpy(state_.macros, state_.snapshots[i].values, sizeof(state_.macros));
                    internalMacroMask_.fetch_or(state_.macroActive, std::memory_order_acq_rel);
                    noteMorphActive_ = false;
                } else {
                    noteMorphActive_ = true;
                }
            }
            break;
        }
        case CmdType::SetAssignActive: {
            const int m = c.a, k = c.b;
            if (m >= 0 && m < kMaxMacros && k >= 0 && k < state_.assignCount[m])
                state_.assigns[m][k].active = (c.x != 0.f);
            break;
        }
        case CmdType::SetAssignment: {
            // Row LED (active) and curve are untouched here: only the target
            // point and the curve preset change (min/max are gone, D6).
            const int m = c.a, k = c.b;
            if (m >= 0 && m < kMaxMacros && k >= 0 && k < state_.assignCount[m]
                && c.out >= 0 && c.out < kMaxOuts) {
                Assignment& a = state_.assigns[m][k];
                a.out = c.out;
                const int newCurve = (c.curve >= 0 && c.curve < CurveCount) ? c.curve : CurveLinear;
                if (newCurve != a.curve) {
                    a.curve = newCurve;
                    a.pointCount = 0;   // preset switch regenerates the curve
                }
            }
            break;
        }
        case CmdType::AddOut: {
            // a >= 0 and free: reveal that exact slot; otherwise next free ("+").
            int i = -1;
            if (c.a >= 0 && c.a < kMaxOuts && (state_.outActive & (1ull << c.a)) == 0)
                i = c.a;
            else
                i = firstFreeSlot(state_.outActive, kMaxOuts);
            if (i >= 0)
                state_.outActive |= 1ull << i;
            break;
        }
        case CmdType::RemoveOut: {
            const int i = c.a;
            if (i >= 0 && i < kMaxOuts && (state_.outActive & (1ull << i))) {
                state_.outActive &= ~(1ull << i);
                orphanRows(state_, 1ull << i);
            }
            break;
        }
        case CmdType::SetOutCount: {
            const int n = c.a < 0 ? 0 : (c.a > kMaxOuts ? kMaxOuts : c.a);
            const uint64_t keep = lowMask<uint64_t>(n);
            state_.outActive = keep;
            orphanRows(state_, ~keep & lowMask<uint64_t>(kMaxOuts));
            break;
        }
        case CmdType::SetSettings: {
            Settings s = c.settings;
            if (!(s.smoothingMs >= 0.f))        s.smoothingMs = 0.f;
            if (s.smoothingMs > kMaxSmoothingMs) s.smoothingMs = kMaxSmoothingMs;
            if (s.baseNote < 0)                 s.baseNote = 0;
            if (s.baseNote > 127)               s.baseNote = 127;
            if (!(s.morphTimeMs >= 1.f))        s.morphTimeMs = 1.f;
            if (s.morphTimeMs > 2000.f)         s.morphTimeMs = 2000.f;
            if (!(s.minTimeMs >= 1.f))          s.minTimeMs = 1.f;
            if (s.minTimeMs > 2000.f)           s.minTimeMs = 2000.f;
            if (!(s.maxTimeMs >= s.minTimeMs))  s.maxTimeMs = s.minTimeMs;
            if (s.maxTimeMs > 5000.f)           s.maxTimeMs = 5000.f;
            if (s.gridDivisions < 2)            s.gridDivisions = 2;
            if (s.gridDivisions > 32)           s.gridDivisions = 32;
            if (s.morphView < 0)                s.morphView = 0;
            if (s.morphView > 1)                s.morphView = 1;
            if (!(s.autoSpeed >= 0.05f))        s.autoSpeed = 0.05f;   // D9
            if (s.autoSpeed > 2.f)              s.autoSpeed = 2.f;
            if (!(s.autoInertia >= -1.f))       s.autoInertia = -1.f;  // #4
            if (s.autoInertia > 1.f)            s.autoInertia = 1.f;
            if (!(s.autoSpin >= -360.f))        s.autoSpin = -360.f;
            if (s.autoSpin > 360.f)             s.autoSpin = 360.f;
            const bool viewChanged = s.morphView != state_.settings.morphView;
            const bool autoEnabled = s.autoMorphOn && !state_.settings.autoMorphOn;
            if (autoEnabled) {
                // Switching the autonomous cursor on: start from where the
                // manual cursor stands, keep the last heading, cruise at base
                // speed until a bounce swings it (#4).
                ballX_ = state_.morphX;
                ballY_ = state_.morphY;
                ballSpeed_ = ballSpeedTarget_ = s.autoSpeed;
                morphGlide_ = false;
            }
            state_.settings = s;
            if (viewChanged) {
                surface_.rebuild(state_);
                // #7 (overrides D5 for Matrix->Free): glide the macros to the
                // Free surface target at the cursor; Free->Matrix holds them.
                if (s.morphView == 0)
                    startModeGlide();
                else
                    modeGlideActive_ = false;
            }
            if (autoEnabled && s.morphView == 0)
                startModeGlide();   // #7: Auto ON glides if the macro drive changes
            break;
        }
        case CmdType::SetSnapshotPos: {
            const int i = c.a;
            if (i >= 0 && i < kMaxSnapshots && (state_.snapshotActive & (1u << i))) {
                state_.snapshots[i].x = clamp01(c.x);
                state_.snapshots[i].y = clamp01(c.y);
                surface_.rebuild(state_);
                modeGlideActive_ = false;   // structural edit re-evaluates instantly (#7)
                if (state_.settings.morphView == 0)
                    evaluateSurface();
            }
            break;
        }
        case CmdType::SetCurvePoints: {
            const int m = c.a, k = c.b;
            if (m < 0 || m >= kMaxMacros || k < 0 || k >= state_.assignCount[m])
                break;
            const int n = c.ptCount;
            if (n < 2 || n > kMaxCurvePoints)
                break;
            CurvePoint tmp[kMaxCurvePoints];
            for (int i = 0; i < n; ++i) {
                tmp[i].x = clamp01(c.pts[i].x);
                tmp[i].y = clamp01(c.pts[i].y);
            }
            normalizeCurvePoints(tmp, n);   // X exactly 0 / 1, interior off the boundary (D7/#5)
            for (int i = 2; i < n - 1; ++i) {   // sort interior by x
                CurvePoint p = tmp[i];
                int j = i - 1;
                while (j >= 1 && tmp[j].x > p.x) {
                    tmp[j + 1] = tmp[j];
                    --j;
                }
                tmp[j + 1] = p;
            }
            Assignment& a = state_.assigns[m][k];
            int cnt = 1;
            a.points[0] = tmp[0];
            for (int i = 1; i < n - 1; ++i)
                if (tmp[i].x > a.points[cnt - 1].x && tmp[i].x < 1.f)
                    a.points[cnt++] = tmp[i];
            a.points[cnt++] = tmp[n - 1];
            a.pointCount = cnt;
            a.curve = CurveCustom;
            break;
        }
    }
}

// Autonomous cursor (D9, redesigned by #4): continuous curved flight.
// autoSpin is a signed turn rate (deg/s) applied every tick, so the path
// bends even between bounces (+ = CCW, - = CW). Walls reflect the heading
// hard - no heading smoothing, so the cursor can never stick to a wall.
// autoInertia (-1..1) swings the flight speed after each bounce: the target
// becomes autoSpeed * (1 - 0.8 * inertia) (+ decays, - grows), then both the
// target and the actual speed glide back to autoSpeed. The swing is bounded
// to [0.2, 1.8] * autoSpeed, so even at +1 the cursor keeps bouncing.
void Engine::tickAutoBall(float dt)
{
    if (dt <= 0.f)
        return;
    const Settings& st = state_.settings;

    // Inertia: gradual post-bounce decay/growth and recovery to base speed.
    const float aT = 1.f - std::exp(-dt / 0.6f);
    ballSpeedTarget_ += (st.autoSpeed - ballSpeedTarget_) * aT;
    const float aS = 1.f - std::exp(-dt / 0.2f);
    ballSpeed_ += (ballSpeedTarget_ - ballSpeed_) * aS;

    // Spin: continuous heading rotation (curved trajectory).
    const float a = st.autoSpin * (3.14159265358979f / 180.f) * dt;
    if (a != 0.f) {
        const float ca = std::cos(a), sa = std::sin(a);
        const float rx = ballDirX_ * ca - ballDirY_ * sa;
        const float ry = ballDirX_ * sa + ballDirY_ * ca;
        const float rl = std::sqrt(rx * rx + ry * ry);
        if (rl > 1e-9f) {
            ballDirX_ = rx / rl;
            ballDirY_ = ry / rl;
        }
    }

    float nx = ballX_ + ballDirX_ * ballSpeed_ * dt;
    float ny = ballY_ + ballDirY_ * ballSpeed_ * dt;

    bool bounced = false;
    if (nx < 0.f)      { nx = 0.f; ballDirX_ = std::fabs(ballDirX_); bounced = true; }
    else if (nx > 1.f) { nx = 1.f; ballDirX_ = -std::fabs(ballDirX_); bounced = true; }
    if (ny < 0.f)      { ny = 0.f; ballDirY_ = std::fabs(ballDirY_); bounced = true; }
    else if (ny > 1.f) { ny = 1.f; ballDirY_ = -std::fabs(ballDirY_); bounced = true; }

    if (bounced)
        ballSpeedTarget_ = st.autoSpeed * (1.f - 0.8f * st.autoInertia);

    ballX_ = nx;
    ballY_ = ny;
    state_.morphX = ballX_;
    state_.morphY = ballY_;
}

void Engine::cancelMorphGlide()
{
    if (!morphGlide_)
        return;
    state_.morphX = morphTargetX_;
    state_.morphY = morphTargetY_;
    morphGlide_ = false;
    evaluateSurface();
}

void Engine::recompute()
{
    float raw[kMaxOuts] = {};
    bool hasFeed[kMaxOuts] = {};
    for (int m = 0; m < kMaxMacros; ++m) {
        if ((state_.macroActive & (1u << m)) == 0)
            continue;   // D2: a deactivated macro emits nothing, links stay alive
        const float x = state_.macros[m];
        for (int k = 0; k < state_.assignCount[m]; ++k) {
            const Assignment& a = state_.assigns[m][k];
            if (!a.active)
                continue;   // D2/D3: row LED off - no contribution
            if ((state_.outActive & (1ull << a.out)) == 0)
                continue;
            const float cv = a.pointCount >= 2
                ? applyCurvePoints(a.points, a.pointCount, x)
                : applyCurve(a.curve, x);
            raw[a.out] += cv;   // the curve covers the whole range (D6)
            hasFeed[a.out] = true;
        }
    }

    // Outs follow the macros instantly: smoothing lives in the X/Y cursor
    // glide (tick), never here, so macro knobs and the A/B fader are real-time.
    // Emission (#8): only a change from the last value handed to FL is sent.
    // An out that just gained feed (init, .flp load, row/macro/out enable or a
    // re-enable after a freeze) adopts its value silently, so assigning a
    // macro never moves a tuned target.
    for (int i = 0; i < kMaxOuts; ++i) {
        if ((state_.outActive & (1ull << i)) == 0) {
            outVals_[i] = 0.f;
            lastSent_[i] = kOutNoBaseline;   // re-activating this out must not jump (#8)
            continue;
        }
        if (!hasFeed[i]) {
            lastSent_[i] = kOutNoBaseline;   // D3 freeze; re-feed seeds silently (#8)
            continue;   // last value holds, nothing is re-sent
        }
        outVals_[i] = clamp01(raw[i]);
        const intptr_t sdk = static_cast<intptr_t>(outVals_[i] * static_cast<float>(kOutScale));
        if (lastSent_[i] == kOutNoBaseline)
            lastSent_[i] = sdk;   // fresh feed: baseline only, no host event (#8)
        else if (sdk != lastSent_[i]) {
            lastSent_[i] = sdk;
            outChangedMask_.fetch_or(1ull << i, std::memory_order_acq_rel);
        }
    }
    firstTick_ = false;
}

void Engine::publishMirror()
{
    const uint32_t s = mirrorSeq_.load(std::memory_order_relaxed);
    mirrorSeq_.store(s + 1, std::memory_order_release);   // odd: writing
    mirror_.s = state_;
    std::memcpy(mirror_.outs, outVals_, sizeof(outVals_));
    mirrorSeq_.store(s + 2, std::memory_order_release);   // even: stable
    mirrorDirty_ = false;
}

bool Engine::readMirror(State& s, float outVals[kMaxOuts]) const
{
    for (int attempt = 0; attempt < 8; ++attempt) {
        const uint32_t s1 = mirrorSeq_.load(std::memory_order_acquire);
        if (s1 & 1u)
            continue;
        s = mirror_.s;
        std::memcpy(outVals, mirror_.outs, sizeof(mirror_.outs));
        const uint32_t s2 = mirrorSeq_.load(std::memory_order_acquire);
        if (s1 == s2)
            return true;
    }
    return false;
}

void Engine::tick(float dt)
{
    bool work = false;

    if (pendingFull_.ready.exchange(false, std::memory_order_acq_rel)) {
        state_ = pendingFull_.s;
        resetOutBaselines();   // a restored .flp never moves FL either (#8)
        firstTick_ = true;
        noteMorphActive_ = false;
        noteStackSize_ = 0;
        noteOffMask_[0].store(0, std::memory_order_relaxed);
        noteOffMask_[1].store(0, std::memory_order_relaxed);
        morphGlide_ = false;
        modeGlideActive_ = false;
        drive_ = Drive::None;
        morphTargetX_ = state_.morphX;
        morphTargetY_ = state_.morphY;
        ballX_ = state_.morphX;
        ballY_ = state_.morphY;
        ballSpeed_ = ballSpeedTarget_ = state_.settings.autoSpeed;
        surface_.rebuild(state_);   // saved macros stay authoritative until an edit
        work = true;
    }

    if (flushFlag_.exchange(false, std::memory_order_acq_rel)) {
        cancelMorphGlide();   // break smoothing continuity: jump to the target
        cancelModeGlide();
        noteStackSize_ = 0;   // playback seek: held notes are gone
        work = true;
    }

    uint32_t t = ringTail_.load(std::memory_order_relaxed);
    const uint32_t h = ringHead_.load(std::memory_order_acquire);
    while (t != h) {
        applyCommand(ring_[t]);
        t = (t + 1) & (kCommandRingSize - 1);
        work = true;
    }
    ringTail_.store(t, std::memory_order_release);

    const uint32_t mask = inputMask_.exchange(0, std::memory_order_acq_rel);
    if (mask != 0) {
        // A manual macro / fader / scene write takes over from the cursor
        // glide (#7). Knobs are strictly real-time: they snap-cancel any macro
        // glide. The fader/scene glide into A/B via writeMacros (no snap).
        if (mask & (lowMask<uint32_t>(kMaxMacros) | (1u << 10) | (1u << 13) | (1u << 14)))
            cancelMorphGlide();
        if (mask & lowMask<uint32_t>(kMaxMacros)) {
            cancelModeGlide();
            drive_ = Drive::Knob;
        }
        for (int i = 0; i < kMaxMacros; ++i)
            if (mask & (1u << i))
                state_.macros[i] = clamp01(macroInput_[i].load(std::memory_order_relaxed));
        if (mask & (1u << 10)) {
            state_.fader = clamp01(faderInput_.load(std::memory_order_relaxed));
            applyFader();
        }
        if (mask & ((1u << 11) | (1u << 12))) {
            if (mask & (1u << 11))
                morphTargetX_ = clamp01(morphXInput_.load(std::memory_order_relaxed));
            if (mask & (1u << 12))
                morphTargetY_ = clamp01(morphYInput_.load(std::memory_order_relaxed));
            if (state_.settings.autoMorphOn) {
                // Manual cursor movement repositions the ball (D9) - no glide,
                // the autonomous cursor continues from the dragged point.
                morphGlide_ = false;
                ballX_ = state_.morphX = morphTargetX_;
                ballY_ = state_.morphY = morphTargetY_;
            } else {
                morphGlide_ = true;
            }
        }
        if (mask & (1u << 13))
            loadScene(true, sceneAInput_.load(std::memory_order_relaxed));
        if (mask & (1u << 14))
            loadScene(false, sceneBInput_.load(std::memory_order_relaxed));
        work = true;
    }

    if (morphGlide_) {
        const float tau = state_.settings.smoothingMs * 0.001f;
        if (firstTick_ || tau <= 0.f || dt <= 0.f) {
            state_.morphX = morphTargetX_;
            state_.morphY = morphTargetY_;
            morphGlide_ = false;
        } else {
            const float alpha = 1.f - std::exp(-dt / tau);
            state_.morphX += (morphTargetX_ - state_.morphX) * alpha;
            state_.morphY += (morphTargetY_ - state_.morphY) * alpha;
            if (std::fabs(morphTargetX_ - state_.morphX) < kSmoothEps
                && std::fabs(morphTargetY_ - state_.morphY) < kSmoothEps) {
                state_.morphX = morphTargetX_;
                state_.morphY = morphTargetY_;
                morphGlide_ = false;
            }
        }
        evaluateSurface();
        work = true;
    }

    // Note-ons first, then note-offs: a very short note in the same tick ends
    // up removed from the stack and retriggers the newest note still held (D4).
    uint32_t read = noteOnRead_.load(std::memory_order_relaxed);
    for (int i = 0; i < kNoteRingSize; ++i) {
        const uint64_t ev = noteOnRing_[read & (kNoteRingSize - 1)]
                                .exchange(0, std::memory_order_acq_rel);
        if (ev == 0)
            break;   // producer claimed but has not written yet: retry next tick
        ++read;
        const int note = static_cast<int>(ev & 0xFFFFFFFFu) - 1000;
        const int vel = static_cast<int>(ev >> 32);
        pushNoteStack(note, vel);
        startNoteMorph(note, vel);
        work = true;
    }
    noteOnRead_.store(read, std::memory_order_relaxed);

    const uint64_t off0 = noteOffMask_[0].exchange(0, std::memory_order_acq_rel);
    const uint64_t off1 = noteOffMask_[1].exchange(0, std::memory_order_acq_rel);
    if (off0 | off1) {
        bool topDropped = false;
        for (int w = 0; w < 2; ++w) {
            uint64_t m = w ? off1 : off0;
            while (m != 0) {
                const int bit = lowestBit64Local(m);
                const int note = (w << 6) + bit;
                if (removeNoteStack(note))
                    topDropped = true;
                work = true;
            }
        }
        // Release of the newest note falls back to the previous one; an empty
        // stack holds the current position (D4).
        if (topDropped && noteStackSize_ > 0) {
            const NoteEntry& top = noteStack_[noteStackSize_ - 1];
            startNoteMorph(top.note, top.vel);
        }
    }

    // Autonomous X/Y cursor (D9). It keeps moving during a note morph but the
    // morph owns the macros until it finishes; in Matrix mode only the marker
    // moves (macros are not morphed by the cursor, D5). The ball keeps flying
    // during a macro glide too: evaluateSurface retargets the glide, so the
    // macros chase the moving surface and settle without a jump (#7).
    if (state_.settings.autoMorphOn) {
        tickAutoBall(dt);
        morphTargetX_ = state_.morphX;
        morphTargetY_ = state_.morphY;
        if (!noteMorphActive_ && state_.settings.morphView == 0)
            evaluateSurface();
        work = true;
    }

    // Mode-transition glide (#7): smoothstep from the effective values at the
    // switch to the new mode's target over smoothingMs. Mutually exclusive
    // with the note morph (each cancels the other on start).
    if (modeGlideActive_) {
        modeGlideElapsed_ += dt * 1000.f;
        float t01 = modeGlideDuration_ > 0.f ? modeGlideElapsed_ / modeGlideDuration_ : 1.f;
        t01 = t01 > 1.f ? 1.f : t01;
        const float s = t01 * t01 * (3.f - 2.f * t01);
        for (int m = 0; m < kMaxMacros; ++m)
            state_.macros[m] = modeGlideFrom_[m] + (modeGlideTo_[m] - modeGlideFrom_[m]) * s;
        internalMacroMask_.fetch_or(state_.macroActive, std::memory_order_acq_rel);
        if (t01 >= 1.f)
            modeGlideActive_ = false;
        work = true;
    }

    if (noteMorphActive_) {
        noteMorphElapsed_ += dt * 1000.f;
        float t01 = noteMorphDuration_ > 0.f ? noteMorphElapsed_ / noteMorphDuration_ : 1.f;
        t01 = t01 > 1.f ? 1.f : t01;
        const float s = t01 * t01 * (3.f - 2.f * t01);   // smoothstep (R2-Q7)
        const Snapshot& to = state_.snapshots[noteMorphTarget_];
        for (int m = 0; m < kMaxMacros; ++m)
            state_.macros[m] = noteMorphFrom_[m] + (to.values[m] - noteMorphFrom_[m]) * s;
        internalMacroMask_.fetch_or(state_.macroActive, std::memory_order_acq_rel);
        if (t01 >= 1.f)
            noteMorphActive_ = false;
        work = true;
    }

    // Standby fast path: ~0% CPU when nothing changed and the glide settled.
    if (!work && !morphGlide_) {
        if (mirrorDirty_)
            publishMirror();
        return;
    }

    recompute();
    publishMirror();
}

intptr_t Engine::outSdkValue(int i) const
{
    return static_cast<intptr_t>(outVals_[i] * static_cast<float>(kOutScale));
}

} // namespace bimbieras
