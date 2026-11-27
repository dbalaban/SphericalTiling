#pragma once

#include <Eigen/Dense>
#include <glad/gl.h>
#include <glm/glm.hpp>

#include <string>
#include <vector>

#include "earth_texture.h"
#include "map_renderer.h"
#include "mesh_construction.h"

namespace spherical_tiling {

class HexPatchMotion;
using TileVertexKey = Eigen::Matrix<GLuint, 2, 1>;

enum MeshType {
  ICOSAHEDRON,
  SUBDIVISION,
  PRIMAL,
  PRIMAL_DEBUG,
  DUAL
};

enum class PerformanceMode {
  Quality = 0,
  Balanced,
  Performance
};

struct Visibility {
  bool isEarthVisible_;
  bool isEarthDebugVisible_;
  bool isReferenceGlobeVisible_;
  bool isIcosahedronVisible_;
  bool isSubdivisionVisible_;
  bool isPrimalMeshVisible_;
  bool isPrimalDebugMeshVisible_;
  bool isDualMeshVisible_;
};

struct GLMesh {
  GLuint vao=0, vbo=0, ebo=0;
  GLsizei indexCount=0;

  GLMesh() = default;
  GLMesh(const GLMesh&) = delete;
  GLMesh& operator=(const GLMesh&) = delete;

  GLMesh(GLMesh&& o) noexcept { *this = std::move(o); }
  GLMesh& operator=(GLMesh&& o) noexcept {
    if (this == &o) return *this;
    destroy();
    vao=o.vao; vbo=o.vbo; ebo=o.ebo; indexCount=o.indexCount;
    o.vao=o.vbo=o.ebo=0; o.indexCount=0;
    return *this;
  }

  ~GLMesh(){ destroy(); }
  void destroy(){
    if (vao) glDeleteVertexArrays(1,&vao);
    if (vbo) glDeleteBuffers(1,&vbo);
    if (ebo) glDeleteBuffers(1,&ebo);
    vao=vbo=ebo=0; indexCount=0;
  }
};

struct GLColorMesh {
  GLuint vao=0, vbo=0, cbo=0, ebo=0;
  GLsizei indexCount=0;

  GLColorMesh() = default;
  GLColorMesh(const GLColorMesh&) = delete;
  GLColorMesh& operator=(const GLColorMesh&) = delete;

  GLColorMesh(GLColorMesh&& o) noexcept { *this = std::move(o); }
  GLColorMesh& operator=(GLColorMesh&& o) noexcept {
    if (this == &o) return *this;
    destroy();
    vao=o.vao; vbo=o.vbo; cbo=o.cbo; ebo=o.ebo; indexCount=o.indexCount;
    o.vao=o.vbo=o.cbo=o.ebo=0; o.indexCount=0;
    return *this;
  }

  ~GLColorMesh(){ destroy(); }
  void destroy(){
    if (vao) glDeleteVertexArrays(1,&vao);
    if (vbo) glDeleteBuffers(1,&vbo);
    if (cbo) glDeleteBuffers(1,&cbo);
    if (ebo) glDeleteBuffers(1,&ebo);
    vao=vbo=cbo=ebo=0; indexCount=0;
  }
};

struct TileVisual {
  Eigen::Vector3f baseColor;
  int atlasIndex = -1;
  Eigen::Vector2f atlasUvMin = Eigen::Vector2f::Zero();
  Eigen::Vector2f atlasUvMax = Eigen::Vector2f::Ones();
};

struct GLAtlasMesh {
  GLuint vao=0, vbo=0, uvbo=0, abo=0, cbo=0, ebo=0;
  GLsizei indexCount=0;

  GLAtlasMesh() = default;
  GLAtlasMesh(const GLAtlasMesh&) = delete;
  GLAtlasMesh& operator=(const GLAtlasMesh&) = delete;

  GLAtlasMesh(GLAtlasMesh&& o) noexcept { *this = std::move(o); }
  GLAtlasMesh& operator=(GLAtlasMesh&& o) noexcept {
    if (this == &o) return *this;
    destroy();
    vao=o.vao; vbo=o.vbo; uvbo=o.uvbo; abo=o.abo; cbo=o.cbo; ebo=o.ebo; indexCount=o.indexCount;
    o.vao=o.vbo=o.uvbo=o.abo=o.cbo=o.ebo=0; o.indexCount=0;
    return *this;
  }

  ~GLAtlasMesh(){ destroy(); }
  void destroy(){
    if (vao) glDeleteVertexArrays(1,&vao);
    if (vbo) glDeleteBuffers(1,&vbo);
    if (uvbo) glDeleteBuffers(1,&uvbo);
    if (abo) glDeleteBuffers(1,&abo);
    if (cbo) glDeleteBuffers(1,&cbo);
    if (ebo) glDeleteBuffers(1,&ebo);
    vao=vbo=uvbo=abo=cbo=ebo=0; indexCount=0;
  }
};

struct GLTexturedMesh {
  GLuint vao=0, vbo=0, tbo=0, ebo=0;
  GLsizei indexCount=0;

  GLTexturedMesh() = default;
  GLTexturedMesh(const GLTexturedMesh&) = delete;
  GLTexturedMesh& operator=(const GLTexturedMesh&) = delete;

  GLTexturedMesh(GLTexturedMesh&& o) noexcept { *this = std::move(o); }
  GLTexturedMesh& operator=(GLTexturedMesh&& o) noexcept {
    if (this == &o) return *this;
    destroy();
    vao=o.vao; vbo=o.vbo; tbo=o.tbo; ebo=o.ebo; indexCount=o.indexCount;
    o.vao=o.vbo=o.tbo=o.ebo=0; o.indexCount=0;
    return *this;
  }

  ~GLTexturedMesh(){ destroy(); }
  void destroy(){
    if (vao) glDeleteVertexArrays(1,&vao);
    if (vbo) glDeleteBuffers(1,&vbo);
    if (tbo) glDeleteBuffers(1,&tbo);
    if (ebo) glDeleteBuffers(1,&ebo);
    vao=vbo=tbo=ebo=0; indexCount=0;
  }
};

class MeshRenderer {
public:
  MeshRenderer();
  ~MeshRenderer();
    
  // Set mesh data for primal (triangular) mesh
  void setMeshConstruct(ConstMeshConstructorPtr mesh);
  void setMeshConstruct(MeshConstructorPtr mesh);

  bool loadEarthTexture(const std::string& path, std::string& error);
  const std::string& getEarthTexturePath() const;
  const DualTopologyReport& getValidationReport() const { return validation_; }
  int getHexPatchCenterCell() const;
  void setPerformanceMode(PerformanceMode mode);
  void setTileColorMode(MapTileColorMode mode);
  PerformanceMode getPerformanceMode() const { return performanceMode_; }
  int getEarthBakeSamplesPerAxis() const;
    
  // Render meshes
  void renderMesh(const GLMesh& mesh, const glm::mat4& mvpMatrix, const glm::vec3& color);
  void renderColoredMesh(const GLColorMesh& mesh, const glm::mat4& mvpMatrix, float shadingStrength);
  void renderAtlasMesh(const GLAtlasMesh& mesh, const glm::mat4& mvpMatrix);
  void renderTexturedMesh(const GLTexturedMesh& mesh, const glm::mat4& mvpMatrix);
  std::optional<int> renderAllMeshes(const MapViewState& view, const Visibility& vis,
                                     std::optional<MapPickPixel> pick);
    
private:
  void setupShaders();

  void createGLMesh(GLMesh& glMesh);
  void createGLColorMesh(GLColorMesh& glMesh);
  void createGLAtlasMesh(GLAtlasMesh& glMesh);
  void createGLTexturedMesh(GLTexturedMesh& glMesh);
  void uploadMeshes();
  void uploadMeshToGL(const Vertices& V, const Edges& E, GLMesh& glMesh, bool usePatchTargets = false);
  void uploadColorMeshToGL(const std::vector<Eigen::Vector3f>& positions,
                           const std::vector<Eigen::Vector3f>& colors,
                           const std::vector<TileVertexKey>& keys,
                           const std::vector<GLuint>& indices,
                           GLColorMesh& glMesh);
  void uploadAtlasMeshToGL(const std::vector<Eigen::Vector3f>& positions,
                           const std::vector<Eigen::Vector2f>& atlasUvs,
                           const std::vector<float>& atlasIndices,
                           const std::vector<Eigen::Vector3f>& fallbackColors,
                           const std::vector<TileVertexKey>& keys,
                           const std::vector<GLuint>& indices,
                           GLAtlasMesh& glMesh);
  void uploadTexturedMeshToGL(const std::vector<Eigen::Vector3f>& positions,
                              const std::vector<Eigen::Vector2f>& uvs,
                              const std::vector<GLuint>& indices,
                              GLTexturedMesh& glMesh);
  void buildEarthMesh();
  void buildEarthAtlasMesh();
  void buildEarthSurfaceMesh();
  void bakeDualCellColors();
  Eigen::Vector3f sampleDualFaceColor(const Face& face) const;
  bool pointInPolygon(const Eigen::Vector2d& point, const std::vector<Eigen::Vector2d>& polygon) const;
  float smoothstep(float edge0, float edge1, float value) const;
  void applyMorphUniforms(GLuint program, const glm::mat4& mvpMatrix, const Eigen::Vector3f& cameraPosition, float morphFactor, float patchFactor = 0.0f) const;
  void updatePatchTexture();
  std::optional<int> pickTile(const MapPickPixel& pixel, const MapViewState& view,
                              bool showReference, float morphFactor, float patchFactor);
  void drawTileOutline(int tile, const glm::vec3& color);
  void uploadEarthTextureToGL();
  Eigen::Vector3f sampleEarthAtDirection(const Eigen::Vector3f& direction) const;
  void rebuildEarthTileAtlases();

  ConstMeshConstructorPtr mesh_;
  EarthTexture earthTexture_;
  DualTopologyReport validation_;
  std::unique_ptr<HexPatchMotion> patchMotion_;
  GLuint patchTexture_ = 0;
  std::vector<Eigen::Vector4f> patchOffsets_;
  std::vector<int> patchVertices_;
  GLuint pickProgram_ = 0;
  GLuint pickFramebuffer_ = 0;
  GLuint pickColor_ = 0;
  GLuint pickDepth_ = 0;
  GLuint tileOutlineBuffer_ = 0;
  struct CachedPick {
    MapPickPixel pixel;
    glm::mat4 mvp;
    Eigen::Vector3f cameraPosition;
    float morphFactor;
    float patchFactor;
    bool showReference;
    std::optional<int> tile;
  };
  std::optional<CachedPick> cachedPick_;
  std::vector<TileVisual> tileVisuals_;
  std::vector<Eigen::Vector3f> dualCellColors_;
  PerformanceMode performanceMode_;
  MapTileColorMode tileColorMode_ = MapTileColorMode::Terrain;
    
  // Shader program
  GLuint shaderProgram_;
  GLuint colorShaderProgram_;
  GLuint atlasShaderProgram_;
  GLuint texturedShaderProgram_;
  GLuint earthTextureId_;
  std::vector<GLuint> earthTileAtlasIds_;
  GLint mvpLocation_;
  GLint colorLocation_;
  GLint colorMvpLocation_;
  GLint atlasMvpLocation_;
  GLint atlasSamplerLocations_[8];
  GLint atlasTextureCountLocation_;
  GLint atlasLightDirLocation_;
  GLint texturedMvpLocation_;
  GLint morphMvpLocation_;
  GLint morphFactorLocation_;
  GLint patchFactorLocation_;
  GLint morphAnchorLocation_;
  GLint morphEastLocation_;
  GLint morphNorthLocation_;
  GLint morphRadiusLocation_;
  GLint morphStartAngleLocation_;
  GLint morphEndAngleLocation_;
  GLint colorMorphFactorLocation_;
  GLint colorPatchFactorLocation_;
  GLint colorMorphAnchorLocation_;
  GLint colorMorphEastLocation_;
  GLint colorMorphNorthLocation_;
  GLint colorMorphRadiusLocation_;
  GLint colorMorphStartAngleLocation_;
  GLint colorMorphEndAngleLocation_;
  GLint atlasMorphFactorLocation_;
  GLint atlasPatchFactorLocation_;
  GLint atlasMorphAnchorLocation_;
  GLint atlasMorphEastLocation_;
  GLint atlasMorphNorthLocation_;
  GLint atlasMorphRadiusLocation_;
  GLint atlasMorphStartAngleLocation_;
  GLint atlasMorphEndAngleLocation_;
  GLint texturedMorphFactorLocation_;
  GLint texturedMorphAnchorLocation_;
  GLint texturedMorphEastLocation_;
  GLint texturedMorphNorthLocation_;
  GLint texturedMorphRadiusLocation_;
  GLint texturedMorphStartAngleLocation_;
  GLint texturedMorphEndAngleLocation_;
  GLint texturedSamplerLocation_;
  GLint texturedUseTextureLocation_;
  GLint texturedFallbackColorLocation_;

  // GL Meshes
  GLMesh icosahedronMesh_;
  GLMesh subdivisionMesh_;
  GLMesh primalMesh_;
  GLMesh primalDebugMesh_;
  GLMesh dualMesh_;
  GLColorMesh earthMesh_;
  GLAtlasMesh earthAtlasMesh_;
  GLTexturedMesh earthSurfaceMesh_;

  glm::vec3 cIco{0.9f,0.8f,0.2f};
  glm::vec3 cSub{0.1f,0.7f,0.9f};
  glm::vec3 cPN{0.9f,0.2f,0.2f};
  glm::vec3 cPD{0.9f,0.4f,0.9f};
  glm::vec3 cDual{0.1f,0.1f,0.1f}; 

  bool viewsCreated_;
};

} // namespace spherical_tiling
