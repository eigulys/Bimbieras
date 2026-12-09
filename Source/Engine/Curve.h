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

float applyCurve(int id, float x);
float applyCurvePoints(const CurvePoint* pts, int n, float x);
// Materializes a preset as editable breakpoints (endpoints (0,0)/(1,1)).
int generatePresetPoints(int id, CurvePoint* pts, int maxPoints);
const char* curveName(int id);

} // namespace bimbieras
