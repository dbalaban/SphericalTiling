#pragma once

#include <Eigen/Dense>
#include <glm/glm.hpp>

#include <memory>
#include <optional>
#include <string>

#include "mesh_construction.h"

namespace spherical_tiling {

class MeshRenderer;

enum class MapPerformanceMode {
  Quality = 0,
  Balanced,
  Performance
};

enum class MapTileColorMode {
  Terrain,
  AreaPerPerimeter,
  Area,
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
  bool useLocalHexPatches = false;
  // Set to the frame interval to advance an active patch transition.
  double elapsedSeconds = 0.0;
  std::optional<int> selectedTile;
};

// Framebuffer coordinates with the origin at the top left.
struct MapPickPixel {
  int x;
  int y;
  int width;
  int height;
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
  void setTileColorMode(MapTileColorMode mode);
  MapPerformanceMode getPerformanceMode() const;
  int getRasterBakeSamplesPerAxis() const;

  const DualTopologyReport& getTopologyReport() const;
  int getHexPatchCenterCell() const;
  std::optional<int> render(const MapViewState& viewState, const MapRenderVisibility& visibility,
                            std::optional<MapPickPixel> pick = std::nullopt);

private:
  std::unique_ptr<MeshRenderer> impl_;
};

} // namespace spherical_tiling
