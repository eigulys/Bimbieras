#include "Engine.h"
#include "Curve.h"

#include <cmath>
#include <cstring>

namespace bimbieras {

State makeDefaultState()
{
    State s;
    for (int i = 0; i < kInitialMacros; ++i) {
        s.macroActive |= 1u << i;
        // Out-of-the-box mapping: Macro i -> Out i+1, full range, linear.
        s.assignCount[i] = 1;
        s.assigns[i][0] = Assignment { i, 0.f, 1.f, CurveLinear, 0, {} };
    }
    for (int i = 0; i < kInitialSnapshots; ++i) {
        s.snapshotActive |= 1u << i;   // all start at identical macro positions (R3-Q5)
        defaultSnapshotPos(i, s.snapshots[i].x, s.snapshots[i].y);
    }
    s.outActive = lowMask<uint64_t>(kInitialOuts);   // sequential: A1..A4
    s.aSlot = 0;
    s.bSlot = 1;
    s.fader = 0.f;
    return s;
}

void Engine::init(const State& s)
{
    state_ = s;
    for (int i = 0; i < kMaxOuts; ++i) {
        outVals_[i] = 0.f;
        lastSent_[i] = -1;   // force a first send
    }
    morphTargetX_ = s.morphX;
    morphTargetY_ = s.morphY;
    morphGlide_ = false;
    firstTick_ = true;
    mirrorDirty_ = true;
    noteMorphActive_ = false;
    surface_.rebuild(state_);
    outChangedMask_.store(0, std::memory_order_relaxed);
    internalMacroMask_.store(0, std::memory_order_relaxed);
    inputMask_.store(0, std::memory_order_relaxed);
    noteEvent_.store(0, std::memory_order_relaxed);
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
    const uint64_t ev = static_cast<uint64_t>(static_cast<uint32_t>(note + 1000))
                      | (static_cast<uint64_t>(static_cast<uint32_t>(vel127)) << 32);
    noteEvent_.store(ev, std::memory_order_release);   // last-note-wins (chords)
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
    for (int i = 0; i < kMaxMacros; ++i)
        state_.macros[i] = a.values[i] + (b.values[i] - a.values[i]) * t;
    internalMacroMask_.fetch_or(state_.macroActive, std::memory_order_acq_rel);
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

void Engine::evaluateSurface()
{
    if (activeCount(state_.snapshotActive) == 0)
        return;
    int slots[3];
    float w[3];
    const int n = surface_.evaluate(state_.morphX, state_.morphY, slots, w);
    if (n == 0)
        return;
    for (int m = 0; m < kMaxMacros; ++m) {
        float v = 0.f;
        for (int j = 0; j < n; ++j)
            v += w[j] * state_.snapshots[slots[j]].values[m];
        state_.macros[m] = clamp01(v);
    }
    internalMacroMask_.fetch_or(state_.macroActive, std::memory_order_acq_rel);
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
        case CmdType::AddMacro: {
            const int i = firstFreeSlot(state_.macroActive, kMaxMacros);
            if (i >= 0)
                state_.macroActive |= 1u << i;
            break;
        }
        case CmdType::RemoveMacro: {
            const int i = c.a;
            if (i >= 0 && i < kMaxMacros && (state_.macroActive & (1u << i))) {
                state_.macroActive &= ~(1u << i);
                state_.assignCount[i] = 0;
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
                evaluateSurface();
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
            // MorphTime, same mechanism as note-triggered morph).
            const int i = c.a;
            if (i >= 0 && i < kMaxSnapshots && (state_.snapshotActive & (1u << i))) {
                cancelMorphGlide();
                std::memcpy(noteMorphFrom_, state_.macros, sizeof(noteMorphFrom_));
                noteMorphTarget_ = i;
                noteMorphElapsed_ = 0.f;
                noteMorphDuration_ = state_.settings.morphTimeMs;
                noteMorphActive_ = true;
            }
            break;
        }
        case CmdType::AddAssignment: {
            const int m = c.a;
            if (m >= 0 && m < kMaxMacros && (state_.macroActive & (1u << m))
                && state_.assignCount[m] < kMaxAssignments) {
                const int out = firstActiveSlot(state_.outActive, kMaxOuts);
                state_.assigns[m][state_.assignCount[m]++] =
                    Assignment { out >= 0 ? out : 0, 0.f, 1.f, CurveLinear, 0, {} };
            }
            break;
        }
        case CmdType::RemoveAssignment: {
            const int m = c.a, k = c.b;
            if (m >= 0 && m < kMaxMacros && k >= 0 && k < state_.assignCount[m]) {
                for (int j = k; j < state_.assignCount[m] - 1; ++j)
                    state_.assigns[m][j] = state_.assigns[m][j + 1];
                --state_.assignCount[m];
            }
            break;
        }
        case CmdType::SetAssignment: {
            const int m = c.a, k = c.b;
            if (m >= 0 && m < kMaxMacros && k >= 0 && k < state_.assignCount[m]
                && c.out >= 0 && c.out < kMaxOuts) {
                Assignment& a = state_.assigns[m][k];
                a.out = c.out;
                a.min = clamp01(c.x);
                a.max = clamp01(c.y);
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
                for (int m = 0; m < kMaxMacros; ++m) {
                    int n = 0;
                    for (int k = 0; k < state_.assignCount[m]; ++k)
                        if (state_.assigns[m][k].out != i)
                            state_.assigns[m][n++] = state_.assigns[m][k];
                    state_.assignCount[m] = n;
                }
            }
            break;
        }
        case CmdType::SetOutCount: {
            const int n = c.a < 0 ? 0 : (c.a > kMaxOuts ? kMaxOuts : c.a);
            const uint64_t keep = lowMask<uint64_t>(n);
            const uint64_t removed = state_.outActive & ~keep;
            state_.outActive = keep;
            for (int i = 0; i < kMaxOuts; ++i) {
                if ((removed & (1ull << i)) == 0)
                    continue;
                for (int m = 0; m < kMaxMacros; ++m) {
                    int w = 0;
                    for (int k = 0; k < state_.assignCount[m]; ++k)
                        if (state_.assigns[m][k].out != i)
                            state_.assigns[m][w++] = state_.assigns[m][k];
                    state_.assignCount[m] = w;
                }
            }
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
            const bool viewChanged = s.morphView != state_.settings.morphView;
            state_.settings = s;
            if (viewChanged) {
                // Same X/Y cursor, new snapshot layout -> macros re-evaluate.
                surface_.rebuild(state_);
                evaluateSurface();
            }
            break;
        }
        case CmdType::SetSnapshotPos: {
            const int i = c.a;
            if (i >= 0 && i < kMaxSnapshots && (state_.snapshotActive & (1u << i))) {
                state_.snapshots[i].x = clamp01(c.x);
                state_.snapshots[i].y = clamp01(c.y);
                surface_.rebuild(state_);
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
            tmp[0] = { 0.f, 0.f };           // endpoints fixed (R2-Q3)
            tmp[n - 1] = { 1.f, 1.f };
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
    for (int m = 0; m < kMaxMacros; ++m) {
        if ((state_.macroActive & (1u << m)) == 0)
            continue;
        const float x = state_.macros[m];
        for (int k = 0; k < state_.assignCount[m]; ++k) {
            const Assignment& a = state_.assigns[m][k];
            if ((state_.outActive & (1ull << a.out)) == 0)
                continue;
            const float cv = a.pointCount >= 2
                ? applyCurvePoints(a.points, a.pointCount, x)
                : applyCurve(a.curve, x);
            raw[a.out] += a.min + cv * (a.max - a.min);
        }
    }

    // Outs follow the macros instantly: smoothing lives in the X/Y cursor
    // glide (tick), never here, so macro knobs and the A/B fader are real-time.
    for (int i = 0; i < kMaxOuts; ++i) {
        if ((state_.outActive & (1ull << i)) == 0) {
            outVals_[i] = 0.f;
            continue;
        }
        outVals_[i] = clamp01(raw[i]);
        const intptr_t sdk = static_cast<intptr_t>(outVals_[i] * static_cast<float>(kOutScale));
        if (sdk != lastSent_[i]) {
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
        firstTick_ = true;
        noteMorphActive_ = false;
        morphGlide_ = false;
        morphTargetX_ = state_.morphX;
        morphTargetY_ = state_.morphY;
        surface_.rebuild(state_);   // saved macros stay authoritative until an edit
        work = true;
    }

    if (flushFlag_.exchange(false, std::memory_order_acq_rel)) {
        cancelMorphGlide();   // break smoothing continuity: jump to the target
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
        // glide: finish it instantly so the real-time value wins.
        if (mask & (lowMask<uint32_t>(kMaxMacros) | (1u << 10) | (1u << 13) | (1u << 14)))
            cancelMorphGlide();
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
            morphGlide_ = true;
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

    const uint64_t ev = noteEvent_.exchange(0, std::memory_order_acq_rel);
    if (ev != 0) {
        const int note = static_cast<int>(ev & 0xFFFFFFFFu) - 1000;
        const int vel = static_cast<int>(ev >> 32);
        const int slot = note - state_.settings.baseNote;
        if (slot >= 0 && slot < kMaxSnapshots && (state_.snapshotActive & (1u << slot))) {
            cancelMorphGlide();
            if (state_.armedScene >= 0) {
                // Armed Load A/B: the note picks the scene's snapshot instead
                // of triggering a note morph; the arm consumes itself.
                loadScene(state_.armedScene == 0, slot);
                state_.armedScene = -1;
            } else {
                std::memcpy(noteMorphFrom_, state_.macros, sizeof(noteMorphFrom_));
                noteMorphTarget_ = slot;
                noteMorphElapsed_ = 0.f;
                const Settings& st = state_.settings;
                if (st.velocityMode) {
                    const int v = vel < 1 ? 1 : (vel > 127 ? 127 : vel);
                    noteMorphDuration_ = st.maxTimeMs
                        + (st.minTimeMs - st.maxTimeMs) * (static_cast<float>(v - 1) / 126.f);
                } else {
                    noteMorphDuration_ = st.morphTimeMs;
                }
                noteMorphActive_ = true;
            }
        }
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
