#include "map_renderer.h"

#include "mesh_renderer.h"

#include <utility>

namespace spherical_tiling {

namespace {

PerformanceMode toInternal(MapPerformanceMode mode) {
  switch (mode) {
    case MapPerformanceMode::Quality:
      return PerformanceMode::Quality;
    case MapPerformanceMode::Balanced:
      return PerformanceMode::Balanced;
    case MapPerformanceMode::Performance:
      return PerformanceMode::Performance;
  }
  return PerformanceMode::Balanced;
}

MapPerformanceMode fromInternal(PerformanceMode mode) {
  switch (mode) {
    case PerformanceMode::Quality:
      return MapPerformanceMode::Quality;
    case PerformanceMode::Balanced:
      return MapPerformanceMode::Balanced;
    case PerformanceMode::Performance:
      return MapPerformanceMode::Performance;
  }
  return MapPerformanceMode::Balanced;
}

} // namespace

MapRenderer::MapRenderer()
    : impl_(std::make_unique<MeshRenderer>()) {}

MapRenderer::~MapRenderer() = default;

MapRenderer::MapRenderer(MapRenderer&&) noexcept = default;

MapRenderer& MapRenderer::operator=(MapRenderer&&) noexcept = default;

void MapRenderer::setTileMesh(ConstMeshConstructorPtr mesh) {
  impl_->setMeshConstruct(std::move(mesh));
}

void MapRenderer::setTileMesh(MeshConstructorPtr mesh) {
  impl_->setMeshConstruct(std::move(mesh));
}

bool MapRenderer::loadRasterImage(const std::string& path, std::string& error) {
  return impl_->loadEarthTexture(path, error);
}

const std::string& MapRenderer::getRasterImagePath() const {
  return impl_->getEarthTexturePath();
}

void MapRenderer::setPerformanceMode(MapPerformanceMode mode) {
  impl_->setPerformanceMode(toInternal(mode));
}

MapPerformanceMode MapRenderer::getPerformanceMode() const {
  return fromInternal(impl_->getPerformanceMode());
}

void MapRenderer::setTileColorMode(MapTileColorMode mode) {
  impl_->setTileColorMode(mode);
}

int MapRenderer::getRasterBakeSamplesPerAxis() const {
  return impl_->getEarthBakeSamplesPerAxis();
}

const DualTopologyReport& MapRenderer::getTopologyReport() const {
  return impl_->getValidationReport();
}

int MapRenderer::getHexPatchCenterCell() const {
  return impl_->getHexPatchCenterCell();
}

std::optional<int> MapRenderer::render(const MapViewState& viewState, const MapRenderVisibility& visibility,
                                      std::optional<MapPickPixel> pick) {
  const Visibility internalVisibility{
    visibility.showTileSurface,
    visibility.showTileDebugColors,
    visibility.showReferenceSurface,
    visibility.showIcosahedron,
    visibility.showSubdivision,
    visibility.showPrimalMesh,
    visibility.showPrimalDebugMesh,
    visibility.showDualMesh,
  };
  return impl_->renderAllMeshes(viewState, internalVisibility, pick);
}

} // namespace spherical_tiling
