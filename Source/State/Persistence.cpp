#include "Persistence.h"
#include "Engine/Curve.h"

namespace bimbieras::persistence {

static juce::var floatArrayToVar(const float* v, int n)
{
    juce::Array<juce::var> arr;
    arr.ensureStorageAllocated(n);
    for (int i = 0; i < n; ++i)
        arr.add(static_cast<double>(v[i]));
    return juce::var(arr);
}

static void varToFloatArray(const juce::var& v, float* out, int n)
{
    if (const auto* arr = v.getArray())
        for (int i = 0; i < n && i < arr->size(); ++i)
            out[i] = static_cast<float>((*arr)[i]);
}

juce::ValueTree stateToTree(const State& s)
{
    juce::ValueTree root("Bimbieras");
    root.setProperty("version", kStateVersion, nullptr);

    juce::ValueTree macros("Macros");
    macros.setProperty("activeMask", static_cast<int>(s.macroActive), nullptr);
    macros.setProperty("values", floatArrayToVar(s.macros, kMaxMacros), nullptr);
    root.addChild(macros, -1, nullptr);

    juce::ValueTree assigns("Assignments");
    for (int m = 0; m < kMaxMacros; ++m) {
        juce::ValueTree perMacro("A");
        perMacro.setProperty("i", m, nullptr);
        perMacro.setProperty("count", s.assignCount[m], nullptr);
        for (int k = 0; k < s.assignCount[m]; ++k) {
            const Assignment& a = s.assigns[m][k];
            juce::ValueTree item("a");
            item.setProperty("out", a.out, nullptr);
            item.setProperty("active", a.active ? 1 : 0, nullptr);
            item.setProperty("curve", a.curve, nullptr);
            if (a.pointCount >= 2) {
                item.setProperty("pc", a.pointCount, nullptr);
                float xy[kMaxCurvePoints * 2];
                for (int i = 0; i < a.pointCount; ++i) {
                    xy[i * 2] = a.points[i].x;
                    xy[i * 2 + 1] = a.points[i].y;
                }
                item.setProperty("pts", floatArrayToVar(xy, a.pointCount * 2), nullptr);
            }
            perMacro.addChild(item, -1, nullptr);
        }
        assigns.addChild(perMacro, -1, nullptr);
    }
    root.addChild(assigns, -1, nullptr);

    juce::ValueTree snaps("Snapshots");
    snaps.setProperty("activeMask", static_cast<int>(s.snapshotActive), nullptr);
    for (int i = 0; i < kMaxSnapshots; ++i) {
        juce::ValueTree snap("S");
        snap.setProperty("i", i, nullptr);
        snap.setProperty("v", floatArrayToVar(s.snapshots[i].values, kMaxMacros), nullptr);
        snap.setProperty("x", static_cast<double>(s.snapshots[i].x), nullptr);
        snap.setProperty("y", static_cast<double>(s.snapshots[i].y), nullptr);
        snaps.addChild(snap, -1, nullptr);
    }
    root.addChild(snaps, -1, nullptr);

    juce::ValueTree outs("Outs");
    outs.setProperty("activeMask", static_cast<int64_t>(s.outActive), nullptr);
    root.addChild(outs, -1, nullptr);

    juce::ValueTree morph("Morph");
    morph.setProperty("aSlot", s.aSlot, nullptr);
    morph.setProperty("bSlot", s.bSlot, nullptr);
    morph.setProperty("fader", static_cast<double>(s.fader), nullptr);
    morph.setProperty("morphX", static_cast<double>(s.morphX), nullptr);
    morph.setProperty("morphY", static_cast<double>(s.morphY), nullptr);
    root.addChild(morph, -1, nullptr);

    juce::ValueTree settings("Settings");
    settings.setProperty("smoothingMs", static_cast<double>(s.settings.smoothingMs), nullptr);
    settings.setProperty("baseNote", s.settings.baseNote, nullptr);
    settings.setProperty("velocityMode", s.settings.velocityMode, nullptr);
    settings.setProperty("morphTimeMs", static_cast<double>(s.settings.morphTimeMs), nullptr);
    settings.setProperty("minTimeMs", static_cast<double>(s.settings.minTimeMs), nullptr);
    settings.setProperty("maxTimeMs", static_cast<double>(s.settings.maxTimeMs), nullptr);
    settings.setProperty("gridDivisions", s.settings.gridDivisions, nullptr);
    settings.setProperty("gridSnap", s.settings.gridSnap, nullptr);
    settings.setProperty("morphView", s.settings.morphView, nullptr);
    settings.setProperty("autoMorphOn", s.settings.autoMorphOn ? 1 : 0, nullptr);
    settings.setProperty("autoSpeed", static_cast<double>(s.settings.autoSpeed), nullptr);
    settings.setProperty("autoInertia", static_cast<double>(s.settings.autoInertia), nullptr);
    settings.setProperty("autoSpin", static_cast<double>(s.settings.autoSpin), nullptr);
    root.addChild(settings, -1, nullptr);

    return root;
}

bool treeToState(const juce::ValueTree& tree, State& out)
{
    if (!tree.isValid() || !tree.hasType("Bimbieras"))
        return false;
    // v5 is the only loadable schema (D6, #4): older states carried min/max,
    // dynamic assignment counts or the old auto-cursor semantics (spin as
    // degrees per bounce, inertia as 0..1 heading smoothing), so they are
    // refused instead of migrated - the caller keeps the default state.
    if (static_cast<int>(tree.getProperty("version", 0)) != kStateVersion)
        return false;

    State s = makeDefaultState();

    if (auto macros = tree.getChildWithName("Macros"); macros.isValid()) {
        s.macroActive = static_cast<uint32_t>(static_cast<int>(macros.getProperty("activeMask", 0)))
                        & lowMask<uint32_t>(kMaxMacros);
        varToFloatArray(macros.getProperty("values"), s.macros, kMaxMacros);
        for (float& v : s.macros)
            v = clamp01(v);
    }

    if (auto outs = tree.getChildWithName("Outs"); outs.isValid())
        s.outActive = static_cast<uint64_t>(static_cast<int64_t>(outs.getProperty("activeMask", 0)))
                      & lowMask<uint64_t>(kMaxOuts);

    if (auto assigns = tree.getChildWithName("Assignments"); assigns.isValid()) {
        // 12 fixed rows always exist; only the stored ones are overlaid.
        for (int m = 0; m < kMaxMacros; ++m) {
            auto perMacro = assigns.getChildWithProperty("i", m);
            if (!perMacro.isValid())
                continue;
            const int count = juce::jlimit(0, kMaxAssignments,
                                           static_cast<int>(perMacro.getProperty("count", 0)));
            int k = 0;
            for (int j = 0; j < perMacro.getNumChildren() && k < count; ++j) {
                auto item = perMacro.getChild(j);
                if (!item.hasType("a"))
                    continue;
                Assignment a = s.assigns[m][k];
                a.out = juce::jlimit(0, kMaxOuts - 1, static_cast<int>(item.getProperty("out", 0)));
                a.active = static_cast<bool>(static_cast<int>(item.getProperty("active", 0)));
                a.curve = juce::jlimit(0, CurveCount - 1, static_cast<int>(item.getProperty("curve", 0)));
                const int pc = juce::jlimit(0, kMaxCurvePoints,
                                            static_cast<int>(item.getProperty("pc", 0)));
                if (pc >= 2) {
                    float xy[kMaxCurvePoints * 2] = {};
                    varToFloatArray(item.getProperty("pts"), xy, pc * 2);
                    for (int i = 0; i < pc; ++i) {
                        a.points[i].x = clamp01(xy[i * 2]);
                        a.points[i].y = clamp01(xy[i * 2 + 1]);
                    }
                    normalizeCurvePoints(a.points, pc);   // #5: weld endpoint X on load too
                    a.pointCount = pc;
                } else {
                    a.pointCount = 0;
                }
                s.assigns[m][k++] = a;
            }
            s.assignCount[m] = kMaxAssignments;   // rows are fixed (D2)
        }
    }

    if (auto snaps = tree.getChildWithName("Snapshots"); snaps.isValid()) {
        s.snapshotActive = static_cast<uint32_t>(static_cast<int>(snaps.getProperty("activeMask", 0)))
                           & lowMask<uint32_t>(kMaxSnapshots);
        for (int i = 0; i < kMaxSnapshots; ++i) {
            auto snap = snaps.getChildWithProperty("i", i);
            if (snap.isValid()) {
                varToFloatArray(snap.getProperty("v"), s.snapshots[i].values, kMaxMacros);
                if (snap.hasProperty("x")) {
                    s.snapshots[i].x = clamp01(static_cast<float>(static_cast<double>(snap.getProperty("x", 0.5))));
                    s.snapshots[i].y = clamp01(static_cast<float>(static_cast<double>(snap.getProperty("y", 0.5))));
                } else {
                    defaultSnapshotPos(i, s.snapshots[i].x, s.snapshots[i].y);   // v1 migration
                }
            }
        }
    }

    if (auto morph = tree.getChildWithName("Morph"); morph.isValid()) {
        s.aSlot = static_cast<int>(morph.getProperty("aSlot", 0));
        s.bSlot = static_cast<int>(morph.getProperty("bSlot", 1));
        s.fader = clamp01(static_cast<float>(static_cast<double>(morph.getProperty("fader", 0.0))));
        s.morphX = clamp01(static_cast<float>(static_cast<double>(morph.getProperty("morphX", 0.5))));
        s.morphY = clamp01(static_cast<float>(static_cast<double>(morph.getProperty("morphY", 0.5))));
        if (s.aSlot < 0 || s.aSlot >= kMaxSnapshots || !(s.snapshotActive & (1u << s.aSlot)))
            s.aSlot = firstActiveSlot(s.snapshotActive, kMaxSnapshots);
        if (s.bSlot < 0 || s.bSlot >= kMaxSnapshots || !(s.snapshotActive & (1u << s.bSlot)))
            s.bSlot = firstActiveSlot(s.snapshotActive, kMaxSnapshots);
    }

    if (auto settings = tree.getChildWithName("Settings"); settings.isValid()) {
        s.settings.smoothingMs = juce::jlimit(0.f, kMaxSmoothingMs,
            static_cast<float>(static_cast<double>(settings.getProperty("smoothingMs", 10.0))));
        s.settings.baseNote = juce::jlimit(0, 127, static_cast<int>(settings.getProperty("baseNote", 60)));
        s.settings.velocityMode = static_cast<bool>(settings.getProperty("velocityMode", false));
        s.settings.morphTimeMs = juce::jlimit(1.f, 2000.f,
            static_cast<float>(static_cast<double>(settings.getProperty("morphTimeMs", 100.0))));
        s.settings.minTimeMs = juce::jlimit(1.f, 2000.f,
            static_cast<float>(static_cast<double>(settings.getProperty("minTimeMs", 10.0))));
        s.settings.maxTimeMs = juce::jlimit(s.settings.minTimeMs, 5000.f,
            static_cast<float>(static_cast<double>(settings.getProperty("maxTimeMs", 1000.0))));
        s.settings.gridDivisions = juce::jlimit(2, 32, static_cast<int>(settings.getProperty("gridDivisions", 12)));
        s.settings.gridSnap = static_cast<bool>(settings.getProperty("gridSnap", true));
        s.settings.morphView = juce::jlimit(0, 1, static_cast<int>(settings.getProperty("morphView", 0)));
        s.settings.autoMorphOn = static_cast<bool>(static_cast<int>(settings.getProperty("autoMorphOn", 0)));
        s.settings.autoSpeed = juce::jlimit(0.05f, 2.f,
            static_cast<float>(static_cast<double>(settings.getProperty("autoSpeed", 0.25))));
        s.settings.autoInertia = juce::jlimit(-1.f, 1.f,
            static_cast<float>(static_cast<double>(settings.getProperty("autoInertia", 0.5))));
        s.settings.autoSpin = juce::jlimit(-360.f, 360.f,
            static_cast<float>(static_cast<double>(settings.getProperty("autoSpin", 0.0))));
    }

    out = s;
    return true;
}

bool saveToStream(IStream* stream, const State& s)
{
    if (stream == nullptr)
        return false;
    const auto tree = stateToTree(s);
    juce::MemoryOutputStream mos;
    tree.writeToStream(mos);
    const int32_t size = static_cast<int32_t>(mos.getDataSize());
    ULONG written = 0;
    if (FAILED(stream->Write(&size, sizeof(size), &written)) || written != sizeof(size))
        return false;
    if (FAILED(stream->Write(mos.getData(), static_cast<ULONG>(size), &written))
        || written != static_cast<ULONG>(size))
        return false;
    return true;
}

bool loadFromStream(IStream* stream, State& out)
{
    if (stream == nullptr)
        return false;
    int32_t size = 0;
    ULONG read = 0;
    if (FAILED(stream->Read(&size, sizeof(size), &read)) || read != sizeof(size))
        return false;
    if (size <= 0 || size > 16 * 1024 * 1024)
        return false;
    juce::MemoryBlock mb(static_cast<size_t>(size));
    if (FAILED(stream->Read(mb.getData(), static_cast<ULONG>(size), &read))
        || read != static_cast<ULONG>(size))
        return false;
    const auto tree = juce::ValueTree::readFromData(mb.getData(), mb.getSize());
    return treeToState(tree, out);
}

} // namespace bimbieras::persistence
