#pragma once
// Radial prism solver, mm. One workspace per active character.
// Arrays contain 3 offsets per vertex in muscle, fat and skin order.
// Reference spacing: thickness[i] from muscle to fat and skin_mm from fat to skin.
namespace rengine::lsg {
struct FasciaStats { float worst_before, worst_after, min_gap; int contacts, passes; };
bool project_fascia(float* offsets, const float* thickness, int count,
                    const int* triangles, int faces, float skin_mm, int level,
                    FasciaStats& stats) noexcept;
}
