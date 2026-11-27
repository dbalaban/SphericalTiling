#include "camera.h"
#include "map_renderer.h"
#include "mesh_construction.h"

#include <glad/gl.h>
#include <GLFW/glfw3.h>

#include "imgui.h"
#include "backends/imgui_impl_glfw.h"
#include "backends/imgui_impl_opengl3.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <chrono>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <stdexcept>

using namespace spherical_tiling;

namespace {

constexpr int kWindowWidth = 1280;
constexpr int kWindowHeight = 720;
constexpr const char* kGlslVersion = "#version 330";
constexpr float kMinCameraDistance = 1.05f;
constexpr float kCameraNearPlane = 0.025f;
constexpr double kClickSlop = 4.0;

struct AppState {
  double radius = 1.0;
  int frequency = 6;

  bool showEarth = true;
  bool showEarthDebug = false;
  bool showReferenceGlobe = false;
  bool showIcosahedron = false;
  bool showSubdivision = false;
  bool showPrimal = false;
  bool showPrimalDebug = false;
  bool showDual = true;
  bool enableMorph = true;
  bool useLocalHexPatches = true;
  MapPerformanceMode performanceMode = MapPerformanceMode::Balanced;
  MapTileColorMode tileColorMode = MapTileColorMode::Terrain;

  bool needsRebuild = true;
  bool dragging = false;
  bool pressedOnGlobe = false;
  bool clickPending = false;
  double pressX = 0.0;
  double pressY = 0.0;
  double releaseX = 0.0;
  double releaseY = 0.0;
  double lastMouseX = 0.0;
  double lastMouseY = 0.0;
  int framebufferWidth = kWindowWidth;
  int framebufferHeight = kWindowHeight;
  std::optional<int> hoveredTile;
  std::optional<int> selectedTile;

  Camera camera;
  std::shared_ptr<MapRenderer> renderer;
  std::shared_ptr<MeshConstructor> mesh;
  std::string earthStatus;
  double lastRebuildMs = 0.0;
  double frameTimeMs = 0.0;
};

void glfwErrorCallback(int error, const char* description) {
  std::cerr << "[GLFW Error " << error << "]: " << description << '\n';
}

MapRenderVisibility getVisibility(const AppState& state) {
  return MapRenderVisibility{
    state.showEarth,
    state.showEarthDebug,
    state.showReferenceGlobe,
    state.showIcosahedron,
    state.showSubdivision,
    state.showPrimal,
    state.showPrimalDebug,
    state.showDual,
  };
}

void rebuildMesh(AppState& state) {
  const auto started = std::chrono::steady_clock::now();
  if (!state.mesh || state.mesh->getFrequency() != state.frequency) {
    state.selectedTile.reset();
  }
  state.hoveredTile.reset();
  state.clickPending = false;
  state.mesh = std::make_shared<MeshConstructor>(
      state.radius, static_cast<uint16_t>(state.frequency));
  state.renderer->setTileMesh(state.mesh);
  const auto finished = std::chrono::steady_clock::now();
  state.lastRebuildMs = std::chrono::duration<double, std::milli>(finished - started).count();
  state.needsRebuild = false;
}

void framebufferSizeCallback(GLFWwindow* window, int width, int height) {
  auto* state = static_cast<AppState*>(glfwGetWindowUserPointer(window));
  if (!state) {
    return;
  }

  state->framebufferWidth = width;
  state->framebufferHeight = height;
  glViewport(0, 0, width, height);
  if (height > 0) {
    state->camera.setPerspective(45.0f, static_cast<float>(width) / static_cast<float>(height), kCameraNearPlane, 100.0f);
  }
}

void mouseButtonCallback(GLFWwindow* window, int button, int action, int mods) {
  (void)mods;
  auto* state = static_cast<AppState*>(glfwGetWindowUserPointer(window));
  if (!state || button != GLFW_MOUSE_BUTTON_LEFT) {
    return;
  }

  ImGuiIO& io = ImGui::GetIO();
  if (action == GLFW_PRESS && !io.WantCaptureMouse) {
    state->pressedOnGlobe = true;
    glfwGetCursorPos(window, &state->pressX, &state->pressY);
    state->lastMouseX = state->pressX;
    state->lastMouseY = state->pressY;
  } else if (action == GLFW_RELEASE) {
    state->clickPending = state->pressedOnGlobe && !state->dragging && !io.WantCaptureMouse;
    if (state->clickPending) {
      glfwGetCursorPos(window, &state->releaseX, &state->releaseY);
    }
    state->pressedOnGlobe = false;
    state->dragging = false;
  }
}

void cursorPosCallback(GLFWwindow* window, double xpos, double ypos) {
  auto* state = static_cast<AppState*>(glfwGetWindowUserPointer(window));
  if (!state) {
    return;
  }

  if (!state->pressedOnGlobe) {
    return;
  }

  ImGuiIO& io = ImGui::GetIO();
  if (io.WantCaptureMouse) {
    state->pressedOnGlobe = false;
    state->dragging = false;
    return;
  }
  if (!state->dragging) {
    const double dx = xpos - state->pressX;
    const double dy = ypos - state->pressY;
    const double distance = std::hypot(dx, dy);
    if (distance <= kClickSlop) {
      return;
    }
    state->lastMouseX = state->pressX + dx * kClickSlop / distance;
    state->lastMouseY = state->pressY + dy * kClickSlop / distance;
    state->dragging = true;
  }

  const double dx = xpos - state->lastMouseX;
  const double dy = ypos - state->lastMouseY;
  // Horizontal drag changes azimuth; vertical drag changes latitude.
  // Scale the angular rate with altitude so nearby tiles stay easy to track.
  const float altitude = state->camera.getDistance() - 1.0f;
  const float dragRate = 0.01f * std::min(altitude / 2.0f, 1.0f);
  state->camera.rotate(static_cast<float>(-dx) * dragRate, static_cast<float>(dy) * dragRate);
  state->lastMouseX = xpos;
  state->lastMouseY = ypos;
}

void scrollCallback(GLFWwindow* window, double xoffset, double yoffset) {
  (void)window;
  (void)xoffset;
  ImGuiIO& io = ImGui::GetIO();
  if (io.WantCaptureMouse) {
    return;
  }

  auto* state = static_cast<AppState*>(glfwGetWindowUserPointer(window));
  if (state) {
    const float distance = state->camera.getDistance();
    const float altitude = (distance - 1.0f) * std::exp(static_cast<float>(-yoffset) * 0.35f);
    state->camera.zoom(std::clamp(1.0f + altitude, kMinCameraDistance, 20.0f) - distance);
  }
}

float computeMorphFactor(const AppState& state) {
  if (!state.enableMorph) {
    return 0.0f;
  }

  const float frequency = state.mesh ? state.mesh->getFrequency() : state.frequency;
  const float zoomStart = state.useLocalHexPatches ? 1.0f + std::min(2.6f, 48.0f / frequency) : 3.6f;
  const float zoomEnd = state.useLocalHexPatches ? 1.0f + std::min(0.8f, 8.0f / frequency) : 1.2f;
  const float distance = state.camera.getDistance();
  float factor = (zoomStart - distance) / (zoomStart - zoomEnd);
  if (factor < 0.0f) factor = 0.0f;
  if (factor > 1.0f) factor = 1.0f;
  return factor * factor * (3.0f - 2.0f * factor);
}

std::optional<MapPickPixel> cursorPixel(GLFWwindow* window, const AppState& state) {
  if (state.dragging || ImGui::GetIO().WantCaptureMouse ||
      state.framebufferWidth <= 0 || state.framebufferHeight <= 0) {
    return std::nullopt;
  }
  int width, height;
  double x, y;
  glfwGetWindowSize(window, &width, &height);
  if (state.clickPending) {
    x = state.releaseX;
    y = state.releaseY;
  } else {
    if (!glfwGetWindowAttrib(window, GLFW_HOVERED)) {
      return std::nullopt;
    }
    glfwGetCursorPos(window, &x, &y);
  }
  if (width <= 0 || height <= 0 || x < 0.0 || y < 0.0 || x >= width || y >= height) {
    return std::nullopt;
  }
  return MapPickPixel{static_cast<int>(x * state.framebufferWidth / width),
                      static_cast<int>(y * state.framebufferHeight / height),
                      state.framebufferWidth, state.framebufferHeight};
}

const char* performanceModeLabel(MapPerformanceMode mode) {
  switch (mode) {
    case MapPerformanceMode::Quality:
      return "Quality";
    case MapPerformanceMode::Balanced:
      return "Balanced";
    case MapPerformanceMode::Performance:
      return "Performance";
  }
  return "Balanced";
}

void applyPerformanceDefaults(AppState& state) {
  if (state.frequency <= 32) {
    return;
  }

  if (state.performanceMode != MapPerformanceMode::Quality) {
    state.showEarthDebug = false;
    state.showReferenceGlobe = false;
    state.showIcosahedron = false;
    state.showSubdivision = false;
    state.showPrimalDebug = false;
  }
  if (state.performanceMode == MapPerformanceMode::Performance) {
    state.showPrimal = false;
    state.showDual = false;
  }
}

void renderUi(AppState& state) {
  static const double minRadius = 0.25;
  static const double maxRadius = 5.0;
  static int maxSliderFrequency = 64;

  ImGui::SetNextWindowPos(ImVec2(12, 12), ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowSize(ImVec2(360, 500), ImGuiCond_FirstUseEver);
  if (ImGui::Begin("Spherical Tiling")) {
    ImGui::Text("Polygon-first Earth viewer");
    ImGui::Separator();

    bool rebuildRequested = false;
    rebuildRequested |= ImGui::SliderInt("Frequency (q)", &state.frequency, 1, maxSliderFrequency);
    rebuildRequested |= ImGui::InputInt("Manual q", &state.frequency);
    if (state.frequency < 1) state.frequency = 1;
    if (state.frequency > 128) state.frequency = 128;
    rebuildRequested |= ImGui::SliderScalar("Radius", ImGuiDataType_Double, &state.radius, &minRadius, &maxRadius, "%.2f");
    int modeIndex = static_cast<int>(state.performanceMode);
    if (ImGui::Combo("Render Mode", &modeIndex, "Quality\0Balanced\0Performance\0")) {
      state.performanceMode = static_cast<MapPerformanceMode>(modeIndex);
      state.renderer->setPerformanceMode(state.performanceMode);
      applyPerformanceDefaults(state);
    }

    if (ImGui::Button("Rebuild")) {
      state.needsRebuild = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("Reset Camera")) {
      state.camera.reset();
    }

    if (rebuildRequested) {
      ImGui::TextUnformatted("Press Rebuild to apply mesh changes");
    }
    if (state.frequency > 64) {
      ImGui::TextWrapped("High-q warning: values above 64 are available for testing, but overlays and rebuild times will become expensive even on the GPU path.");
    }

    ImGui::SeparatorText("Base Surface");
    int tileColorIndex = static_cast<int>(state.tileColorMode);
    if (ImGui::Combo("Tile Colors", &tileColorIndex, "Earth\0Area / Perimeter / Median\0Area / Median\0")) {
      state.tileColorMode = static_cast<MapTileColorMode>(tileColorIndex);
      state.renderer->setTileColorMode(state.tileColorMode);
    }
    const bool showTerrain = state.tileColorMode == MapTileColorMode::Terrain;
    if (showTerrain) {
      ImGui::Checkbox("Tile Earth", &state.showEarth);
      ImGui::Checkbox("Reference Globe", &state.showReferenceGlobe);
    } else {
      ImGui::TextColored(ImVec4(0.40f, 0.62f, 1.0f, 1.0f), "0.95 or less");
      ImGui::SameLine();
      ImGui::TextUnformatted("1.00 median");
      ImGui::SameLine();
      ImGui::TextColored(ImVec4(1.0f, 0.42f, 0.34f, 1.0f), "1.05 or more");
    }

    ImGui::SeparatorText("Overlays");
    if (showTerrain) {
      ImGui::Checkbox("Tile Earth Debug", &state.showEarthDebug);
    }
    ImGui::Checkbox("Icosahedron", &state.showIcosahedron);
    ImGui::Checkbox("Subdivision", &state.showSubdivision);
    ImGui::Checkbox("Primal", &state.showPrimal);
    ImGui::Checkbox("Primal Debug", &state.showPrimalDebug);
    ImGui::Checkbox("Dual Outline", &state.showDual);

    ImGui::SeparatorText("Morph");
    ImGui::Checkbox("Enable Zoom Morph", &state.enableMorph);
    ImGui::Checkbox("Follow View With Regular Hex Patches", &state.useLocalHexPatches);
    if (state.useLocalHexPatches && state.mesh && computeMorphFactor(state) > 0.0f) {
      const int center = state.renderer->getHexPatchCenterCell();
      if (center < 0) {
        ImGui::TextUnformatted("Spherical tiles in this area");
      } else {
        ImGui::Text("Patch cell %d", center);
      }
    }
    ImGui::Text("Morph factor: %.2f", computeMorphFactor(state));
    ImGui::Text("Camera distance: %.2f globe radii", state.camera.getDistance());
    ImGui::Text("Azimuth: %.1f deg", state.camera.getAzimuth() * 180.0f / static_cast<float>(M_PI));
    ImGui::Text("Latitude: %.1f deg", state.camera.getLatitude() * 180.0f / static_cast<float>(M_PI));
    if (state.hoveredTile) {
      ImGui::Text("Hover tile %d", *state.hoveredTile);
    }
    if (state.selectedTile) {
      ImGui::Text("Selected tile %d", *state.selectedTile);
    }

    ImGui::SeparatorText("Performance");
    ImGui::Text("Mode: %s", performanceModeLabel(state.performanceMode));
    ImGui::Text("Bake samples/axis: %d", state.renderer->getRasterBakeSamplesPerAxis());
    ImGui::Text("Last rebuild: %.1f ms", state.lastRebuildMs);
    ImGui::Text("Frame time: %.2f ms (%.1f FPS)", state.frameTimeMs, state.frameTimeMs > 0.0 ? 1000.0 / state.frameTimeMs : 0.0);

    if (state.mesh) {
      const Mesh& subdivided = state.mesh->getSubdividedMesh();
      const Mesh& dual = state.mesh->getDualMesh();
      const DualTopologyReport& report = state.renderer->getTopologyReport();
      ImGui::SeparatorText("Counts");
      ImGui::Text("Subdivided vertices: %ld", static_cast<long>(subdivided.vertices.cols()));
      ImGui::Text("Subdivided faces:    %ld", static_cast<long>(subdivided.faces.size()));
      ImGui::Text("Dual faces:          %ld", static_cast<long>(dual.faces.size()));
      ImGui::Text("Pentagons:           %ld", static_cast<long>(report.pentagons));
      ImGui::Text("Hexagons:            %ld", static_cast<long>(report.hexagons));
      ImGui::Text("Topology:            %s", report.valid ? "valid" : "invalid");
      if (!report.valid && !report.errors.empty()) {
        ImGui::TextWrapped("%s", report.errors.front().c_str());
      }
    }

    ImGui::SeparatorText("Earth Raster");
    ImGui::TextWrapped("%s", state.earthStatus.c_str());
  }
  ImGui::End();
}

} // namespace

int main() {
  glfwSetErrorCallback(glfwErrorCallback);
  if (!glfwInit()) {
    std::cerr << "Failed to initialize GLFW\n";
    return 1;
  }

  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
  glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

  GLFWwindow* window = glfwCreateWindow(kWindowWidth, kWindowHeight, "Spherical Tiling Viewer", nullptr, nullptr);
  if (!window) {
    std::cerr << "Failed to create GLFW window\n";
    glfwTerminate();
    return 1;
  }

  glfwMakeContextCurrent(window);
  glfwSwapInterval(1);

  if (!gladLoadGL(glfwGetProcAddress)) {
    std::cerr << "Failed to initialize GLAD\n";
    glfwDestroyWindow(window);
    glfwTerminate();
    return 1;
  }

  AppState state;
  state.renderer = std::make_shared<MapRenderer>();
  state.renderer->setPerformanceMode(state.performanceMode);
  state.camera.setPerspective(45.0f, static_cast<float>(kWindowWidth) / static_cast<float>(kWindowHeight), kCameraNearPlane, 100.0f);
  std::string textureError;
  if (state.renderer->loadRasterImage("assets/earth/blue_marble_5400x2700_december.jpg", textureError)) {
    state.earthStatus = "Loaded assets/earth/blue_marble_5400x2700_december.jpg";
  } else {
    state.earthStatus = "Earth raster load failed: " + textureError;
  }

  glfwSetWindowUserPointer(window, &state);
  glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);
  glfwSetMouseButtonCallback(window, mouseButtonCallback);
  glfwSetCursorPosCallback(window, cursorPosCallback);
  glfwSetScrollCallback(window, scrollCallback);
  int framebufferWidth, framebufferHeight;
  glfwGetFramebufferSize(window, &framebufferWidth, &framebufferHeight);
  framebufferSizeCallback(window, framebufferWidth, framebufferHeight);

  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGui::StyleColorsDark();
  ImGui_ImplGlfw_InitForOpenGL(window, true);
  ImGui_ImplOpenGL3_Init(kGlslVersion);

  glEnable(GL_DEPTH_TEST);
  glClearColor(0.92f, 0.94f, 0.98f, 1.0f);

  try {
    rebuildMesh(state);
  } catch (const std::exception& ex) {
    std::cerr << "Initial mesh build failed: " << ex.what() << '\n';
  }

  auto lastFrameStart = std::chrono::steady_clock::now();
  while (!glfwWindowShouldClose(window)) {
    const auto frameStarted = std::chrono::steady_clock::now();
    const double elapsedSeconds = std::chrono::duration<double>(frameStarted - lastFrameStart).count();
    lastFrameStart = frameStarted;
    glfwPollEvents();

    if (state.needsRebuild) {
      try {
        applyPerformanceDefaults(state);
        rebuildMesh(state);
      } catch (const std::exception& ex) {
        std::cerr << "Mesh rebuild failed: " << ex.what() << '\n';
        state.needsRebuild = false;
      }
    }

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
    renderUi(state);
    ImGui::Render();

    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    Eigen::Matrix4f vp = state.camera.getProjectionMatrix() * state.camera.getViewMatrix();
    vp.leftCols<3>() /= static_cast<float>(state.mesh->getRadius());
    glm::mat4 glmVp;
    std::memcpy(&glmVp[0][0], vp.data(), 16 * sizeof(float));
    const auto pixel = cursorPixel(window, state);
    state.hoveredTile = state.renderer->render(
        MapViewState{glmVp, state.camera.getEyePosition(), computeMorphFactor(state),
                     state.useLocalHexPatches, std::min(elapsedSeconds, 0.05), state.selectedTile},
        getVisibility(state), pixel);
    if (state.clickPending && pixel) {
      state.selectedTile = state.hoveredTile;
    }
    state.clickPending = false;

    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    glfwSwapBuffers(window);
    const auto frameFinished = std::chrono::steady_clock::now();
    const double frameMs = std::chrono::duration<double, std::milli>(frameFinished - frameStarted).count();
    state.frameTimeMs = state.frameTimeMs <= 0.0 ? frameMs : (state.frameTimeMs * 0.9 + frameMs * 0.1);
  }

  ImGui_ImplOpenGL3_Shutdown();
  ImGui_ImplGlfw_Shutdown();
  ImGui::DestroyContext();
  state.renderer.reset();
  glfwDestroyWindow(window);
  glfwTerminate();
  return 0;
}
