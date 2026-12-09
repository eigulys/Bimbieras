#pragma once

#include "StateTypes.h"

namespace bimbieras {

// Morph surface (2c, R3-Q1): Delaunay triangulation of the active snapshot
// positions + barycentric weights. Rebuilt only on structural edits; the
// audio path evaluates weights from fixed arrays, no heap, no locks.
class MorphSurface {
public:
    void rebuild(const State& s);

    // Weights for the cursor position. Returns the number of contributing
    // snapshots (0..3): inside a triangle -> 3, outside the hull -> nearest
    // hull edge (2), single snapshot -> 1.
    int evaluate(float x, float y, int slots[3], float weights[3]) const;

private:
    static constexpr int kMaxTris = 128;
    static constexpr int kMaxHull = 128;

    float vx_[kMaxSnapshots + 3] = {};   // active points + super-triangle
    float vy_[kMaxSnapshots + 3] = {};
    int   slot_[kMaxSnapshots] = {};
    int   count_ = 0;

    int tri_[kMaxTris][3] = {};
    int triCount_ = 0;
    int hull_[kMaxHull][2] = {};
    int hullCount_ = 0;

    void addTri(int a, int b, int c);
    bool inCircumcircle(int t, int p) const;
    float px(int i) const { return vx_[i]; }
    float py(int i) const { return vy_[i]; }
};

} // namespace bimbieras
