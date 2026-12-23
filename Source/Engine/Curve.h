#pragma once

#include "StateTypes.h"

namespace bimbieras {

// Preset ids stay stable across stages; CurveCustom marks an edited
// breakpoint curve (2d). pointCount == 0 means the pure preset formula.
enum CurveId {
    CurveLinear = 0,
    CurveExp,
    CurveLog,
    CurveSCurve,
    CurveCustom,
    CurveCount
};

// Smallest horizontal distance an interior breakpoint may keep from a pinned
// endpoint. Equals the finest grid step (gridDivisions max 32), so snapping is
// never blocked, while a point can no longer sit sub-pixel from the boundary
// and pretend to be one (#5: residual segment -> output jump at the range end).
constexpr float kCurveBoundaryGap = 1.f / 32.f;

float applyCurve(int id, float x);
float applyCurvePoints(const CurvePoint* pts, int n, float x);
// Welds the endpoint X to exactly 0 / 1 (Y stays free, D7) and pulls every
// interior X out of the boundary strip. Returns true if anything changed, so
// callers can tell a stale curve from a normalized one.
bool normalizeCurvePoints(CurvePoint* pts, int n);
// Materializes a preset as editable breakpoints (endpoints (0,0)/(1,1)).
int generatePresetPoints(int id, CurvePoint* pts, int maxPoints);
const char* curveName(int id);

} // namespace bimbieras
