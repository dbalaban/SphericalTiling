#pragma once

#include "mesh_construction.h"

#include <unordered_map>

namespace spherical_tiling {

using PatchOffsets = std::unordered_map<int, Eigen::Vector3d>;

struct HexPatch {
  int centerCell = -1;
  int rings = 0;
  Eigen::Vector3d axis = Eigen::Vector3d::Zero();
  Eigen::Vector3d anchorOffset = Eigen::Vector3d::Zero();
  std::unordered_map<int, Eigen::Vector2i> cells;
  PatchOffsets offsets;
};

class HexPatchMotion {
public:
  void reset();
  bool update(const MeshConstructor& mesh, const Eigen::Vector3d& direction, double elapsedSeconds);
  int centerCell() const { return patch_.centerCell; }
  const PatchOffsets& offsets() const { return displayed_; }

private:
  HexPatch patch_;
  int candidate_ = -1;
  PatchOffsets displayed_;
  PatchOffsets source_;
  double progress_ = 1.0;
  bool viaGlobe_ = false;
};

} // namespace spherical_tiling
