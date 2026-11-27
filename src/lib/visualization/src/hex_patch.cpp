#include "hex_patch.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>
#include <unordered_set>
#include <vector>

namespace spherical_tiling {
namespace {

const std::array<Eigen::Vector2i, 6> directions{{
  {1, 0}, {0, 1}, {-1, 1}, {-1, 0}, {0, -1}, {1, -1}
}};

struct Cell {
  int id;
  Eigen::Vector2i axial;
  int rotation;
  int depth;
};

double latticeSpacing(const MeshConstructor& mesh) {
  return mesh.getRadius() * std::sqrt(8.0 * std::acos(-1.0) /
      (std::sqrt(3.0) * mesh.getPrimalMesh().vertices.cols()));
}

HexPatch buildHexPatch(const MeshConstructor& mesh, int centerCell, int radius) {
  const auto& primal = mesh.getPrimalMesh();
  if (centerCell < 0 || centerCell >= static_cast<int>(primal.faces.size()) ||
      primal.faces[centerCell].size() != 6) {
    return {};
  }

  std::vector<Cell> cells;
  const auto cellCount = static_cast<std::size_t>(1 + 3 * radius * (radius + 1));
  cells.reserve(cellCount);
  cells.push_back({centerCell, Eigen::Vector2i::Zero(), 0, 0});
  for (std::size_t i = 0; i < cells.size(); ++i) {
    const Cell cell = cells[i];
    const Face& neighbors = primal.faces[cell.id];
    for (int j = 0; j < 6; ++j) {
      const int id = neighbors[j];
      const int direction = (j + cell.rotation) % 6;
      const Eigen::Vector2i axial = cell.axial + directions[direction];
      const auto known = std::find_if(cells.begin(), cells.end(), [id](const Cell& other) {
        return other.id == id;
      });
      if (cell.depth == radius && known == cells.end()) {
        continue;
      }
      const Face& ring = primal.faces[id];
      if (ring.size() != 6) {
        return {};
      }
      const auto back = std::find(ring.data(), ring.data() + ring.size(), cell.id);
      if (back == ring.data() + ring.size()) {
        return {};
      }
      const int backDirection = (direction + 3) % 6;
      const int rotation = (backDirection + 6 - static_cast<int>(back - ring.data())) % 6;
      if (known != cells.end()) {
        if (known->axial != axial || known->rotation != rotation) {
          return {};
        }
      } else {
        if (std::any_of(cells.begin(), cells.end(), [&axial](const Cell& other) {
              return other.axial == axial;
            })) {
          return {};
        }
        cells.push_back({id, axial, rotation, cell.depth + 1});
      }
    }
  }
  if (cells.size() != cellCount) {
    return {};
  }

  const Eigen::Vector3d origin = primal.vertices.col(centerCell);
  const Eigen::Vector3d normal = origin.normalized();
  const Face& neighbors = primal.faces[centerCell];
  const Eigen::Vector3d first = primal.vertices.col(neighbors[0]) - origin;
  const Eigen::Vector3d x = (first - normal * first.dot(normal)).normalized();
  const Eigen::Vector3d y = normal.cross(x);
  const double spacing = latticeSpacing(mesh);
  const Eigen::Vector3d stepX = spacing * x;
  const Eigen::Vector3d stepY = spacing * (0.5 * x + (std::sqrt(3.0) / 2.0) * y);

  const auto& dual = mesh.getDualMesh();
  const auto& triangles = mesh.getSubdividedMesh().faces;
  HexPatch patch;
  patch.centerCell = centerCell;
  patch.rings = radius;
  patch.axis = x;
  for (const Cell& cell : cells) {
    patch.cells.emplace(cell.id, cell.axial);
    for (int vertex : dual.faces[cell.id]) {
      if (patch.offsets.count(vertex) != 0) {
        continue;
      }
      Eigen::Vector2i sum = Eigen::Vector2i::Zero();
      int depth = 3;
      bool inside = true;
      for (int id : triangles[vertex]) {
        const auto site = std::find_if(cells.begin(), cells.end(), [id](const Cell& other) {
          return other.id == id;
        });
        if (site == cells.end()) {
          inside = false;
          break;
        }
        sum += site->axial;
        depth = std::min(depth, site->depth);
      }
      if (inside) {
        // Each dual corner is the centroid of three equilateral lattice sites.
        const Eigen::Vector3d planar = origin + (sum.x() * stepX + sum.y() * stepY) / 3.0;
        // Ring-only corners move halfway. Corners shared with the globe stay fixed.
        const double weight = depth == radius ? 0.5 : 1.0;
        patch.offsets.emplace(vertex, weight * (planar - dual.vertices.col(vertex)));
      }
    }
  }
  return patch;
}

Eigen::Vector2i rotateAxial(Eigen::Vector2i point, int turns) {
  for (int i = 0; i < turns; ++i) {
    point = Eigen::Vector2i(-point.y(), point.x() + point.y());
  }
  return point;
}

bool alignOverlap(const MeshConstructor& mesh, const HexPatch& previous, HexPatch& next) {
  std::vector<std::pair<Eigen::Vector2i, Eigen::Vector2i>> shared;
  for (const auto& [id, nextSite] : next.cells) {
    if (const auto found = previous.cells.find(id); found != previous.cells.end()) {
      shared.emplace_back(nextSite, found->second);
    }
  }
  if (shared.size() < 3) {
    return false;
  }
  const auto& [anchorNext, anchorPrevious] = shared.front();
  bool hasArea = false;
  const Eigen::Vector2i firstStep = shared[1].first - anchorNext;
  for (const auto& pair : shared) {
    const Eigen::Vector2i step = pair.first - anchorNext;
    hasArea |= firstStep.x() * step.y() != firstStep.y() * step.x();
  }
  if (!hasArea) {
    return false;
  }
  int turns = 0;
  for (; turns < 6; ++turns) {
    if (std::all_of(shared.begin(), shared.end(), [&](const auto& pair) {
          return rotateAxial(pair.first - anchorNext, turns) == pair.second - anchorPrevious;
        })) {
      break;
    }
  }
  if (turns == 6) {
    return false;
  }

  const auto& primal = mesh.getPrimalMesh().vertices;
  const auto& dual = mesh.getDualMesh().vertices;
  const Eigen::Vector3d origin = primal.col(next.centerCell);
  const Eigen::Vector3d normal = origin.normalized();
  const Eigen::Vector3d oldNormal = primal.col(previous.centerCell).normalized();
  const Eigen::Vector3d transportAxis = oldNormal.cross(normal);
  Eigen::Vector3d transported = previous.axis;
  if (transportAxis.squaredNorm() > 1e-24) {
    const double angle = std::atan2(transportAxis.norm(), oldNormal.dot(normal));
    transported = Eigen::AngleAxisd(angle, transportAxis.normalized()) * transported;
  }
  const Eigen::Vector3d alignedAxis = Eigen::AngleAxisd(turns * std::acos(-1.0) / 3.0, normal)
      * transported;
  const double angle = std::atan2(normal.dot(next.axis.cross(alignedAxis)), next.axis.dot(alignedAxis));
  const Eigen::AngleAxisd rotation(angle, normal);

  // Align the lattice phase at the new chart's anchor while limiting accumulated drift.
  const Eigen::Vector2i oldAtAnchor = rotateAxial(-anchorNext, turns) + anchorPrevious;
  const double spacing = latticeSpacing(mesh);
  const Eigen::Vector3d oldY = oldNormal.cross(previous.axis);
  const Eigen::Vector3d oldOrigin = primal.col(previous.centerCell);
  const Eigen::Vector3d oldCenter = oldOrigin + previous.anchorOffset + spacing * ((oldAtAnchor.x() + 0.5 * oldAtAnchor.y()) *
      previous.axis + (std::sqrt(3.0) / 2.0 * oldAtAnchor.y()) * oldY);
  Eigen::Vector3d shift = oldCenter - origin;
  shift -= normal * normal.dot(shift);
  if (shift.norm() > spacing * 0.15) {
    shift = shift.normalized() * (spacing * 0.15);
  }
  for (auto& [id, offset] : next.offsets) {
    // The outer ring retains its weaker influence after alignment.
    const auto& triangle = mesh.getSubdividedMesh().faces[id];
    double weight = 0.5;
    for (int cell : triangle) {
      const auto axial = next.cells.at(cell);
      const int depth = std::max({std::abs(axial.x()), std::abs(axial.y()), std::abs(axial.sum())});
      if (depth < next.rings) {
        weight = 1.0;
      }
    }
    const Eigen::Vector3d target = dual.col(id) + offset / weight;
    offset = weight * (origin + rotation * (target - origin) + shift - dual.col(id));
  }
  next.axis = alignedAxis;
  next.anchorOffset = shift;
  return true;
}

PatchOffsets blend(const PatchOffsets& from, const PatchOffsets& to, double amount) {
  PatchOffsets result;
  for (const auto& [id, offset] : from) {
    result.emplace(id, (1.0 - amount) * offset);
  }
  for (const auto& [id, offset] : to) {
    const auto entry = result.try_emplace(id, Eigen::Vector3d::Zero()).first;
    entry->second += amount * offset;
  }
  return result;
}

bool positiveOnSegment(double quadratic, double linear, double constant) {
  const double at = quadratic > 0.0 ? std::clamp(-linear / (2.0 * quadratic), 0.0, 1.0) : 1.0;
  return std::min(constant, (quadratic * at + linear) * at + constant) > 0.0;
}

bool validBridge(const MeshConstructor& mesh, const PatchOffsets& from, const PatchOffsets& to) {
  const auto& dual = mesh.getDualMesh();
  const auto& primal = mesh.getPrimalMesh();
  const auto& triangles = mesh.getSubdividedMesh().faces;
  std::unordered_set<int> affected;
  for (const auto* endpoints : {&from, &to}) {
    for (const auto& [id, offset] : *endpoints) {
      for (int cell : triangles[id]) {
        affected.insert(cell);
      }
    }
  }
  for (const int cell : affected) {
    const auto& polygon = dual.faces[cell];
    const auto offsetAt = [](const PatchOffsets& field, int id) -> Eigen::Vector3d {
      const auto it = field.find(id);
      return it == field.end() ? Eigen::Vector3d::Zero().eval() : it->second;
    };
    for (int i = 1; i + 1 < polygon.size(); ++i) {
      // Zoom and chart blend trace a simplex whose corners are the globe,
      // the outgoing patch and the incoming patch. Signed area is quadratic.
      const int a = polygon[0], b = polygon[i], c = polygon[i + 1];
      const auto normal = primal.vertices.col(cell);
      const Eigen::Vector3d u = dual.vertices.col(b) - dual.vertices.col(a);
      const Eigen::Vector3d v = dual.vertices.col(c) - dual.vertices.col(a);
      const Eigen::Vector3d p0 = offsetAt(from, b) - offsetAt(from, a);
      const Eigen::Vector3d q0 = offsetAt(from, c) - offsetAt(from, a);
      const Eigen::Vector3d p1 = offsetAt(to, b) - offsetAt(to, a);
      const Eigen::Vector3d q1 = offsetAt(to, c) - offsetAt(to, a);
      const double aa = p0.cross(q0).dot(normal);
      const double bb = p1.cross(q1).dot(normal);
      const double ab = (p0.cross(q1) + p1.cross(q0)).dot(normal);
      const double a1 = (p0.cross(v) + u.cross(q0)).dot(normal);
      const double b1 = (p1.cross(v) + u.cross(q1)).dot(normal);
      const double area = u.cross(v).dot(normal);
      if (!positiveOnSegment(aa, a1, area) || !positiveOnSegment(bb, b1, area) ||
          !positiveOnSegment(aa + bb - ab, ab - 2.0 * aa + b1 - a1, area + aa + a1)) {
        return false;
      }
      const double determinant = 4.0 * aa * bb - ab * ab;
      if (aa > 0.0 && determinant > 0.0) {
        const double s = (ab * b1 - 2.0 * bb * a1) / determinant;
        const double t = (ab * a1 - 2.0 * aa * b1) / determinant;
        if (s > 0.0 && t > 0.0 && s + t < 1.0 && !(area + 0.5 * (a1 * s + b1 * t) > 0.0)) {
          return false;
        }
      }
    }
  }
  return true;
}

int nearestCell(const MeshConstructor& mesh, int seed, const Eigen::Vector3d& direction) {
  const auto& primal = mesh.getPrimalMesh();
  if (seed < 0) {
    Eigen::Index best;
    (direction.transpose() * primal.vertices).maxCoeff(&best);
    return static_cast<int>(best);
  }
  for (;;) {
    int best = seed;
    double score = direction.dot(primal.vertices.col(seed));
    for (int id : primal.faces[seed]) {
      if (const double nextScore = direction.dot(primal.vertices.col(id)); nextScore > score) {
        score = nextScore;
        best = id;
      }
    }
    if (best == seed) {
      return best;
    }
    seed = best;
  }
}

} // namespace

void HexPatchMotion::reset() {
  *this = HexPatchMotion{};
}

bool HexPatchMotion::update(const MeshConstructor& mesh, const Eigen::Vector3d& direction,
                            double elapsedSeconds) {
  int nearest = nearestCell(mesh, candidate_, direction);
  if (candidate_ >= 0 && nearest != candidate_) {
    const auto& sites = mesh.getPrimalMesh().vertices;
    const Eigen::Vector3d difference = sites.col(nearest) - sites.col(candidate_);
    if (direction.dot(difference) < 0.08 * difference.squaredNorm() / mesh.getRadius()) {
      nearest = candidate_;
    }
  }
  if (nearest != candidate_) {
    candidate_ = nearest;
    HexPatch next;
    bool compatible = false;
    const int largestRadius = mesh.getFrequency() >= 16 ? 5 : 2;
    for (int radius = largestRadius; radius >= 2; --radius) {
      next = buildHexPatch(mesh, nearest, radius);
      if (next.centerCell < 0) {
        continue;
      }
      if (patch_.centerCell >= 0) {
        compatible = alignOverlap(mesh, patch_, next);
      }
      if (validBridge(mesh, {}, next.offsets)) {
        break;
      }
      next = {};
    }
    if (patch_.centerCell >= 0 || next.centerCell >= 0) {
      viaGlobe_ = !compatible || !validBridge(mesh, displayed_, next.offsets);
      // A newly visible or re-entered chart has only one meaningful endpoint.
      viaGlobe_ = viaGlobe_ && !displayed_.empty() && !next.offsets.empty();
      source_ = displayed_;
      patch_ = std::move(next);
      progress_ = 0.0;
    }
  }
  if (progress_ >= 1.0) {
    return false;
  }
  progress_ = std::min(1.0, progress_ + std::max(0.0, elapsedSeconds) / 0.20);
  const auto ease = [](double t) { return t * t * (3.0 - 2.0 * t); };
  if (progress_ == 1.0) {
    displayed_ = patch_.offsets;
    source_.clear();
  } else if (viaGlobe_ && progress_ < 0.5) {
    displayed_ = blend(source_, {}, ease(2.0 * progress_));
  } else if (viaGlobe_) {
    displayed_ = blend({}, patch_.offsets, ease(2.0 * progress_ - 1.0));
  } else {
    displayed_ = blend(source_, patch_.offsets, ease(progress_));
  }
  // Drop offsets below float rendering precision so repeated retargeting
  // cannot accumulate entries from every patch crossed during a long drag.
  const double negligible = mesh.getRadius() * 1e-8;
  for (auto it = displayed_.begin(); it != displayed_.end();) {
    if (it->second.squaredNorm() <= negligible * negligible) {
      it = displayed_.erase(it);
    } else {
      ++it;
    }
  }
  return true;
}

} // namespace spherical_tiling
