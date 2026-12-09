#include "MorphSurface.h"

#include <cmath>

namespace bimbieras {

static float projT(float x, float y, float ax, float ay, float bx, float by)
{
    const float dx = bx - ax, dy = by - ay;
    const float len2 = dx * dx + dy * dy;
    if (len2 < 1e-12f)
        return 0.f;
    const float t = ((x - ax) * dx + (y - ay) * dy) / len2;
    return t < 0.f ? 0.f : (t > 1.f ? 1.f : t);
}

void MorphSurface::addTri(int a, int b, int c)
{
    if (triCount_ >= kMaxTris)
        return;
    const float cross = (px(b) - px(a)) * (py(c) - py(a))
                      - (py(b) - py(a)) * (px(c) - px(a));
    if (cross == 0.f)
        return;   // degenerate
    if (cross < 0.f) {
        const int t = b; b = c; c = t;   // keep CCW for the circumcircle test
    }
    tri_[triCount_][0] = a;
    tri_[triCount_][1] = b;
    tri_[triCount_][2] = c;
    ++triCount_;
}

bool MorphSurface::inCircumcircle(int t, int p) const
{
    const float ax = px(tri_[t][0]) - px(p), ay = py(tri_[t][0]) - py(p);
    const float bx = px(tri_[t][1]) - px(p), by = py(tri_[t][1]) - py(p);
    const float cx = px(tri_[t][2]) - px(p), cy = py(tri_[t][2]) - py(p);
    const float al = ax * ax + ay * ay;
    const float bl = bx * bx + by * by;
    const float cl = cx * cx + cy * cy;
    const float det = al * (bx * cy - cx * by)
                    - bl * (ax * cy - cx * ay)
                    + cl * (ax * by - bx * ay);
    return det > 1e-9f;
}

void MorphSurface::rebuild(const State& s)
{
    count_ = 0;
    triCount_ = 0;
    hullCount_ = 0;
    for (int i = 0; i < kMaxSnapshots; ++i) {
        if ((s.snapshotActive & (1u << i)) == 0)
            continue;
        float x, y;
        if (s.settings.morphView == 1)
            matrixSnapshotPos(i, x, y);   // fixed grid; stored x/y untouched
        else
            x = s.snapshots[i].x, y = s.snapshots[i].y;
        // Nudge coincident nodes so the triangulation stays valid.
        for (int j = 0; j < count_; ++j) {
            const float dx = x - vx_[j], dy = y - vy_[j];
            if (dx * dx + dy * dy < 1e-8f) {
                x += 0.001f * static_cast<float>((i % 3) - 1);
                y += 0.001f * static_cast<float>((i / 3 % 3) - 1);
            }
        }
        slot_[count_] = i;
        vx_[count_] = x;
        vy_[count_] = y;
        ++count_;
    }
    if (count_ < 3)
        return;

    vx_[count_]     = -10.f; vy_[count_]     = -10.f;
    vx_[count_ + 1] =  10.f; vy_[count_ + 1] = -10.f;
    vx_[count_ + 2] =   0.f; vy_[count_ + 2] =  10.f;
    addTri(count_, count_ + 1, count_ + 2);

    // Bowyer-Watson: insert each point into the circumcircle cavity.
    for (int p = 0; p < count_; ++p) {
        bool bad[kMaxTris] = {};
        int badCount = 0;
        for (int t = 0; t < triCount_; ++t)
            if (inCircumcircle(t, p)) {
                bad[t] = true;
                ++badCount;
            }
        if (badCount == 0)
            continue;

        int edges[kMaxTris * 3][2];
        int edgeCount = 0;
        for (int t = 0; t < triCount_; ++t) {
            if (!bad[t])
                continue;
            for (int e = 0; e < 3; ++e) {
                const int a = tri_[t][e], b = tri_[t][(e + 1) % 3];
                bool shared = false;
                for (int u = 0; u < triCount_ && !shared; ++u) {
                    if (u == t || !bad[u])
                        continue;
                    for (int f = 0; f < 3; ++f)
                        if (tri_[u][f] == b && tri_[u][(f + 1) % 3] == a) {
                            shared = true;
                            break;
                        }
                }
                if (!shared && edgeCount < kMaxTris * 3) {
                    edges[edgeCount][0] = a;
                    edges[edgeCount][1] = b;
                    ++edgeCount;
                }
            }
        }

        int n = 0;
        for (int t = 0; t < triCount_; ++t)
            if (!bad[t]) {
                tri_[n][0] = tri_[t][0];
                tri_[n][1] = tri_[t][1];
                tri_[n][2] = tri_[t][2];
                ++n;
            }
        triCount_ = n;
        for (int e = 0; e < edgeCount; ++e)
            addTri(edges[e][0], edges[e][1], p);
    }

    // Drop super-triangle remnants.
    int n = 0;
    for (int t = 0; t < triCount_; ++t) {
        bool touches = false;
        for (int e = 0; e < 3; ++e)
            if (tri_[t][e] >= count_)
                touches = true;
        if (!touches) {
            tri_[n][0] = tri_[t][0];
            tri_[n][1] = tri_[t][1];
            tri_[n][2] = tri_[t][2];
            ++n;
        }
    }
    triCount_ = n;

    // Hull = edges belonging to exactly one triangle.
    for (int t = 0; t < triCount_; ++t)
        for (int e = 0; e < 3; ++e) {
            const int a = tri_[t][e], b = tri_[t][(e + 1) % 3];
            int cnt = 0;
            for (int u = 0; u < triCount_; ++u)
                for (int f = 0; f < 3; ++f)
                    if ((tri_[u][f] == a && tri_[u][(f + 1) % 3] == b)
                        || (tri_[u][f] == b && tri_[u][(f + 1) % 3] == a))
                        ++cnt;
            if (cnt == 1 && hullCount_ < kMaxHull) {
                hull_[hullCount_][0] = a;
                hull_[hullCount_][1] = b;
                ++hullCount_;
            }
        }
}

int MorphSurface::evaluate(float x, float y, int slots[3], float weights[3]) const
{
    if (count_ == 0)
        return 0;
    if (count_ == 1) {
        slots[0] = slot_[0];
        weights[0] = 1.f;
        return 1;
    }
    if (count_ == 2) {
        const float t = projT(x, y, px(0), py(0), px(1), py(1));
        slots[0] = slot_[0]; slots[1] = slot_[1];
        weights[0] = 1.f - t; weights[1] = t;
        return 2;
    }

    for (int t = 0; t < triCount_; ++t) {
        const int ia = tri_[t][0], ib = tri_[t][1], ic = tri_[t][2];
        const float x0 = px(ia), y0 = py(ia);
        const float v0x = px(ib) - x0, v0y = py(ib) - y0;
        const float v1x = px(ic) - x0, v1y = py(ic) - y0;
        const float v2x = x - x0, v2y = y - y0;
        const float d00 = v0x * v0x + v0y * v0y;
        const float d01 = v0x * v1x + v0y * v1y;
        const float d11 = v1x * v1x + v1y * v1y;
        const float d20 = v2x * v0x + v2y * v0y;
        const float d21 = v2x * v1x + v2y * v1y;
        const float den = d00 * d11 - d01 * d01;
        if (std::fabs(den) < 1e-12f)
            continue;
        float v = (d11 * d20 - d01 * d21) / den;
        float w = (d00 * d21 - d01 * d20) / den;
        float u = 1.f - v - w;
        if (u >= -1e-5f && v >= -1e-5f && w >= -1e-5f) {
            u = u < 0.f ? 0.f : u;
            v = v < 0.f ? 0.f : v;
            w = w < 0.f ? 0.f : w;
            const float sum = u + v + w;
            slots[0] = slot_[ia]; slots[1] = slot_[ib]; slots[2] = slot_[ic];
            weights[0] = u / sum; weights[1] = v / sum; weights[2] = w / sum;
            return 3;
        }
    }

    // Outside the hull: nearest hull-edge point (R3-Q1).
    if (hullCount_ > 0) {
        float best = 1e30f;
        int ba = 0, bb = 0;
        float bt = 0.f;
        for (int e = 0; e < hullCount_; ++e) {
            const int a = hull_[e][0], b = hull_[e][1];
            const float t = projT(x, y, px(a), py(a), px(b), py(b));
            const float qx = px(a) + (px(b) - px(a)) * t;
            const float qy = py(a) + (py(b) - py(a)) * t;
            const float d2 = (x - qx) * (x - qx) + (y - qy) * (y - qy);
            if (d2 < best) {
                best = d2;
                ba = a; bb = b; bt = t;
            }
        }
        slots[0] = slot_[ba]; slots[1] = slot_[bb];
        weights[0] = 1.f - bt; weights[1] = bt;
        return 2;
    }

    // Degenerate (all collinear): nearest snapshot.
    float best = 1e30f;
    int bi = 0;
    for (int i = 0; i < count_; ++i) {
        const float d2 = (x - px(i)) * (x - px(i)) + (y - py(i)) * (y - py(i));
        if (d2 < best) {
            best = d2;
            bi = i;
        }
    }
    slots[0] = slot_[bi];
    weights[0] = 1.f;
    return 1;
}

} // namespace bimbieras
