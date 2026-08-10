#pragma once

#include <Eigen/Dense>
#include <glm/glm.hpp>

#include <memory>
#include <string>

#include "mesh_construction.h"

namespace spherical_tiling {

class MeshRenderer;

enum class MapPerformanceMode {
  Quality = 0,
  Balanced,
  Performance
};

struct MapRenderVisibility {
  bool showTileSurface = true;
  bool showTileDebugColors = false;
  bool showReferenceSurface = false;
  bool showIcosahedron = false;
  bool showSubdivision = false;
  bool showPrimalMesh = true;
  bool showPrimalDebugMesh = false;
  bool showDualMesh = true;
};

struct MapViewState {
  glm::mat4 mvpMatrix{1.0f};
  Eigen::Vector3f cameraPosition = Eigen::Vector3f::Zero();
  float morphFactor = 0.0f;
};

class MapRenderer {
public:
  MapRenderer();
  ~MapRenderer();

  MapRenderer(const MapRenderer&) = delete;
  MapRenderer& operator=(const MapRenderer&) = delete;
  MapRenderer(MapRenderer&&) noexcept;
  MapRenderer& operator=(MapRenderer&&) noexcept;

  void setTileMesh(ConstMeshConstructorPtr mesh);
  void setTileMesh(MeshConstructorPtr mesh);

  bool loadRasterImage(const std::string& path, std::string& error);
  const std::string& getRasterImagePath() const;

  void setPerformanceMode(MapPerformanceMode mode);
  MapPerformanceMode getPerformanceMode() const;
  int getRasterBakeSamplesPerAxis() const;

  const DualTopologyReport& getTopologyReport() const;
  void render(const MapViewState& viewState, const MapRenderVisibility& visibility);

private:
  std::unique_ptr<MeshRenderer> impl_;
};

} // namespace spherical_tiling
