#include "Curve.h"

#include <cmath>

namespace bimbieras {

float applyCurve(int id, float x)
{
    x = clamp01(x);
    switch (id) {
        case CurveExp:    return x * x;
        case CurveLog:    return std::sqrt(x);
        case CurveSCurve: return x * x * (3.f - 2.f * x);
        case CurveLinear:
        default:          return x;
    }
}

float applyCurvePoints(const CurvePoint* pts, int n, float x)
{
    if (n < 2)
        return clamp01(x);
    x = clamp01(x);
    if (x <= pts[0].x)
        return pts[0].y;
    for (int i = 1; i < n; ++i) {
        if (x <= pts[i].x) {
            const float span = pts[i].x - pts[i - 1].x;
            const float t = span > 1e-9f ? (x - pts[i - 1].x) / span : 0.f;
            return pts[i - 1].y + (pts[i].y - pts[i - 1].y) * t;
        }
    }
    return pts[n - 1].y;
}

static float clampRange(float v, float lo, float hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

bool normalizeCurvePoints(CurvePoint* pts, int n)
{
    if (pts == nullptr || n < 2)
        return false;
    bool changed = false;
    for (int i = 0; i < n; ++i) {
        float x = clamp01(pts[i].x);
        const float y = clamp01(pts[i].y);
        if (i == 0)
            x = 0.f;
        else if (i == n - 1)
            x = 1.f;
        else
            x = clampRange(x, kCurveBoundaryGap, 1.f - kCurveBoundaryGap);
        changed = changed || (pts[i].x != x) || (pts[i].y != y);
        pts[i].x = x;
        pts[i].y = y;
    }
    return changed;
}

int generatePresetPoints(int id, CurvePoint* pts, int maxPoints)
{
    if (maxPoints < 2)
        return 0;
    if (id == CurveLinear) {
        pts[0] = { 0.f, 0.f };
        pts[1] = { 1.f, 1.f };
        return 2;
    }
    const int n = maxPoints < 9 ? maxPoints : 9;
    for (int i = 0; i < n; ++i) {
        const float x = static_cast<float>(i) / static_cast<float>(n - 1);
        pts[i] = { x, applyCurve(id, x) };
    }
    pts[0] = { 0.f, 0.f };
    pts[n - 1] = { 1.f, 1.f };
    return n;
}

const char* curveName(int id)
{
    switch (id) {
        case CurveExp:    return "Exp";
        case CurveLog:    return "Log";
        case CurveSCurve: return "S-Curve";
        case CurveCustom: return "Custom";
        case CurveLinear:
        default:          return "Linear";
    }
}

} // namespace bimbieras
