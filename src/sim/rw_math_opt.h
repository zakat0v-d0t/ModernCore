#pragma once

namespace mc::sim {

// Installs SSE2 RenderWare math (RwV3dTransformPoint/Points/Vector/Vectors, RwV3dLength, RwV2dLength,
// _rwSqrt, _rwInvSqrt, RwMatrixMultiply, iterative _rwFrameSyncHierarchyLTM) and CCollision::TestLineSphere.
void InstallRwMathOpt();

} // namespace mc::sim
