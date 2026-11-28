#include "mesh_construction.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {

struct Sample {
  double weight;
  double areaRatio;
  double localEdgeRatio95;
  double meanEdgeRatio;
  double worstLocalEdgeRatio;
};

double extentRatio(const std::vector<double>& values) {
  const auto [lo, hi] = std::minmax_element(values.begin(), values.end());
  return *hi / *lo;
}

Sample evaluate(int q, double weight) {
  const MeshConstructor mesh(1.0, static_cast<uint16_t>(q), weight);
  const Mesh& dual = mesh.getDualMesh();
  const Mesh& primal = mesh.getPrimalMesh();
  const auto topology = validateDualTopology(mesh);
  if (!topology.valid || topology.hexagons == 0) {
    throw std::runtime_error("Expected 12 pentagons and at least one hexagon");
  }
  for (const Face& triangle : mesh.getSubdividedMesh().faces) {
    const auto a = primal.vertices.col(triangle[0]);
    const auto b = primal.vertices.col(triangle[1]);
    const auto c = primal.vertices.col(triangle[2]);
    if (!(a.dot(b.cross(c)) > 0.0)) {
      throw std::runtime_error("Inverted or degenerate primal triangle");
    }
  }

  std::vector<double> areas, localRatios, meanLengths;
  areas.reserve(topology.hexagons);
  localRatios.reserve(topology.hexagons);
  meanLengths.reserve(topology.hexagons);
  std::vector<Vertex> corners;
  corners.reserve(6);
  double totalArea = 0.0;
  for (std::size_t cell = 0; cell < dual.faces.size(); ++cell) {
    const Face& face = dual.faces[cell];
    corners.clear();
    double shortest = std::numeric_limits<double>::infinity();
    double longest = 0.0;
    double perimeter = 0.0;
    for (int i = 0; i < face.size(); ++i) {
      const auto a = dual.vertices.col(face[i]);
      const auto b = dual.vertices.col(face[(i + 1) % face.size()]);
      const Vertex normal = a.cross(b);
      if (!(normal.dot(primal.vertices.col(cell)) > 0.0)) {
        throw std::runtime_error("Invalid dual cell winding or degenerate edge");
      }
      const double length = std::atan2(normal.norm(), a.dot(b));
      shortest = std::min(shortest, length);
      longest = std::max(longest, length);
      perimeter += length;
      corners.push_back(a);
    }
    const double area = spherical_tiling::sphericalPolygonAreaT(corners, 1.0);
    totalArea += area;
    if (face.size() == 6) {
      areas.push_back(area);
      localRatios.push_back(longest / shortest);
      meanLengths.push_back(perimeter / 6.0);
    }
  }
  if (!(std::abs(totalArea - 4.0 * std::acos(-1.0)) < 1e-9)) {
    throw std::runtime_error("Dual cells do not sum to the area of the sphere");
  }
  std::sort(localRatios.begin(), localRatios.end());
  const std::size_t percentile = (95 * localRatios.size() + 99) / 100 - 1;
  return {weight, extentRatio(areas), localRatios[percentile],
          extentRatio(meanLengths), localRatios.back()};
}

bool dominates(const Sample& a, const Sample& b) {
  return a.areaRatio <= b.areaRatio &&
         a.localEdgeRatio95 <= b.localEdgeRatio95 &&
         a.meanEdgeRatio <= b.meanEdgeRatio &&
         (a.areaRatio < b.areaRatio ||
          a.localEdgeRatio95 < b.localEdgeRatio95 ||
          a.meanEdgeRatio < b.meanEdgeRatio);
}

bool parseInt(std::string_view arg, int& value) {
  const auto end = arg.data() + arg.size();
  const auto result = std::from_chars(arg.data(), end, value);
  return result.ec == std::errc{} && result.ptr == end;
}

void usage(std::ostream& out) {
  out << "Usage: spherical_tiling_pareto [q=64] [blend_intervals=100]\n"
      << "Writes CSV for the evenly spaced samples, including both projection endpoints.\n";
}

} // namespace

int main(int argc, char** argv) {
  int q = 64;
  int intervals = 100;
  if (argc == 2 && std::string_view(argv[1]) == "--help") {
    usage(std::cout);
    return 0;
  }
  if (argc > 3 || (argc > 1 && !parseInt(argv[1], q)) ||
      (argc > 2 && !parseInt(argv[2], intervals)) ||
      q < 2 || q > 128 || intervals < 1) {
    usage(std::cerr);
    return 1;
  }

  std::vector<Sample> samples;
  for (int64_t i = 0; i <= intervals; ++i) {
    const double weight = static_cast<double>(i) / intervals;
    try {
      samples.push_back(evaluate(q, weight));
    } catch (const std::exception& error) {
      std::cerr << "Invalid sample at weight " << weight << " (" << error.what() << ")\n";
    }
  }
  if (samples.empty()) {
    return 1;
  }
  std::cout << "q,equal_area_weight,hex_area_ratio,p95_within_hex_edge_ratio,"
               "mean_edge_ratio_across_hexes,worst_within_hex_edge_ratio,pareto\n"
            << std::fixed << std::setprecision(9);
  for (const Sample& sample : samples) {
    const bool frontier = std::none_of(samples.begin(), samples.end(), [&](const Sample& other) {
      return dominates(other, sample);
    });
    std::cout << q << ',' << sample.weight << ',' << sample.areaRatio << ','
              << sample.localEdgeRatio95 << ',' << sample.meanEdgeRatio << ','
              << sample.worstLocalEdgeRatio << ',' << frontier << '\n';
  }
}
