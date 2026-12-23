#include "CurvePresets.h"

#include <cstring>

namespace bimbieras {

// Size-prefixed container around the ValueTree stream: ValueTree::readFromStream
// trusts the first compressed int as a string length, so a stray/garbage file
// would make it allocate megabytes. The header rejects anything that is not ours.
static constexpr char kBankMagic[4] = { 'B', 'R', 'P', 'S' };
static constexpr juce::int64 kMaxBankBytes = 1 << 20;   // 99 curves x 16 points fit easily

juce::File CurvePresets::defaultFile()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("Bimbieras")
        .getChildFile("curve_presets.bin");
}

static juce::var pointsToVar(const CurvePoint* pts, int n)
{
    juce::Array<juce::var> arr;
    arr.ensureStorageAllocated(n * 2);
    for (int i = 0; i < n; ++i) {
        arr.add(static_cast<double>(pts[i].x));
        arr.add(static_cast<double>(pts[i].y));
    }
    return juce::var(arr);
}

bool CurvePresets::parse(const juce::ValueTree& root, std::vector<Entry>& out)
{
    if (!root.hasType("CurvePresets"))
        return false;
    out.clear();
    for (int i = 0; i < root.getNumChildren(); ++i) {
        const auto p = root.getChild(i);
        if (!p.hasType("P"))
            continue;
        Entry e;
        e.name = p.getProperty("name", "").toString().trim();
        const int n = juce::jlimit(0, kMaxCurvePoints, static_cast<int>(p.getProperty("n", 0)));
        const juce::var& packed = p.getProperty("pts");
        const auto* arr = packed.getArray();
        // Validate before touching the array: pts[0]/pts[n-1] below would run off
        // the end for a truncated or hand-edited entry.
        if (e.name.isEmpty() || n < 2 || arr == nullptr || arr->size() < n * 2)
            continue;
        for (int j = 0; j < n; ++j) {
            e.pts[j].x = clamp01(static_cast<float>(static_cast<double>((*arr)[j * 2])));
            e.pts[j].y = clamp01(static_cast<float>(static_cast<double>((*arr)[j * 2 + 1])));
        }
        normalizeCurvePoints(e.pts, n);    // endpoint X stays pinned (D7), Y is free; #5 keeps interiors off the boundary
        e.count = n;
        out.push_back(std::move(e));
        if (static_cast<int>(out.size()) >= kMaxEntries)
            break;
    }
    return true;
}

bool CurvePresets::load()
{
    if (!file_.existsAsFile()) {
        entries_.clear();
        return true;
    }
    juce::FileInputStream in(file_);
    if (!in.openedOk())
        return false;
    char magic[4] = {};
    if (in.read(magic, 4) != 4 || std::memcmp(magic, kBankMagic, 4) != 0)
        return false;
    const int payload = in.readInt();
    if (payload <= 0 || static_cast<juce::int64>(payload) > kMaxBankBytes)
        return false;
    const juce::int64 total = in.getTotalLength();
    if (total < static_cast<juce::int64>(payload) + 8)
        return false;
    juce::MemoryBlock mb(static_cast<size_t>(payload));
    if (in.read(mb.getData(), static_cast<size_t>(payload)) != payload)
        return false;

    std::vector<Entry> parsed;
    if (!parse(juce::ValueTree::readFromData(mb.getData(), mb.getSize()), parsed))
        return false;
    entries_ = std::move(parsed);
    return true;
}

juce::ValueTree CurvePresets::toTree() const
{
    juce::ValueTree root("CurvePresets");
    root.setProperty("version", 1, nullptr);
    for (const Entry& e : entries_) {
        juce::ValueTree p("P");
        p.setProperty("name", e.name, nullptr);
        p.setProperty("n", e.count, nullptr);
        p.setProperty("pts", pointsToVar(e.pts, e.count), nullptr);
        root.addChild(p, -1, nullptr);
    }
    return root;
}

bool CurvePresets::save() const
{
    if (!file_.getParentDirectory().createDirectory())
        return false;
    juce::MemoryOutputStream body;
    toTree().writeToStream(body);
    const juce::int32 payload = static_cast<juce::int32>(body.getDataSize());
    if (payload <= 0 || static_cast<juce::int64>(payload) > kMaxBankBytes)
        return false;

    juce::MemoryOutputStream out;
    out.write(kBankMagic, 4);
    out.writeInt(payload);
    out.write(body.getData(), static_cast<size_t>(payload));
    // Written through File::replaceWithData (temp + move): a half-written bank
    // would be worse than a failed save.
    return out.getDataSize() == static_cast<size_t>(payload) + 8
        && file_.replaceWithData(out.getData(), out.getDataSize());
}

int CurvePresets::indexOf(const juce::String& name) const
{
    for (int i = 0; i < numEntries(); ++i)
        if (entries_[static_cast<size_t>(i)].name.equalsIgnoreCase(name.trim()))
            return i;
    return -1;
}

bool CurvePresets::addOrReplace(const juce::String& rawName, const CurvePoint* pts, int n)
{
    const juce::String name = rawName.trim();
    if (name.isEmpty() || pts == nullptr || n < 2 || n > kMaxCurvePoints)
        return false;
    const int existing = indexOf(name);
    if (existing < 0 && isFull())
        return false;

    Entry e;
    e.name = name.substring(0, kMaxNameLength);
    e.count = n;
    for (int i = 0; i < n; ++i) {
        e.pts[i].x = clamp01(pts[i].x);
        e.pts[i].y = clamp01(pts[i].y);
    }
    normalizeCurvePoints(e.pts, n);   // D7 / #5: same boundary rules as the engine

    if (existing >= 0)
        entries_[static_cast<size_t>(existing)] = std::move(e);
    else
        entries_.push_back(std::move(e));
    return save();
}

bool CurvePresets::removeAt(int index)
{
    if (index < 0 || index >= numEntries())
        return false;
    entries_.erase(entries_.begin() + index);
    return save();
}

} // namespace bimbieras
