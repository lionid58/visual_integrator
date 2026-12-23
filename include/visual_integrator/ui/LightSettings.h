#pragma once
#include <glm/glm.hpp>
#include <string>

namespace visual_integrator {

// вся структура посвящена тому,
// чтобы очень просто и быстро передавали данные из
// меню в рендер
enum class DebugView {
  Shaded,
  SmoothNormals,
  GeometricNormals,
  DiffuseOnly,
  ShadowVisibility,
  ShadowDepth,
  NormalDifference
};
enum class DebugLight { Sun, Lamp, Spotlight };
enum class ShadowFilter { PCF5x5, PoissonDisk };

struct ShadowSettings {
  float depthBias = .00005f;
  float normalBias = 1;
  float filterRadius = 2;
  bool useRPDB = true;
  ShadowFilter filter = ShadowFilter::PCF5x5;
};

enum class MaterialType { Metal, Glass, Stone };
struct MaterialSettings {
  glm::vec3 color;
  float reflection;
  float transparency = .95f, ior = 1.5f, absorption = .15f;
};
struct RayTracingSettings {
  bool enabled = false;
  int bounces = 4;
  float scale = .75f;
  MaterialType type = MaterialType::Metal;
  MaterialSettings materials[3] = {
      {{.85f, .88f, .94f}, .9f}, {{.65f, .89f, 1}, 1}, {{.52f, .5f, .48f}, .03f}};
  std::string error;
  MaterialSettings& material() { return materials[static_cast<int>(type)]; }
  void reset_material() { material() = RayTracingSettings{}.materials[static_cast<int>(type)]; }
};
struct LightSettings {
  RayTracingSettings rays;
  bool show_grid = true;
  glm::vec3 background = glm::vec3(42, 42, 53) / 255.f;
  glm::vec3 plane_color{.28f, .30f, .35f}, grid_color{.57f, .62f, .70f};
  DebugView debugView = DebugView::Shaded;
  DebugLight debugLight = DebugLight::Sun;
  bool wireframeOverlay = false;
  bool disableShadows = false;
  int cubeFace = 0;
  unsigned int depthPreview = 0;
  ShadowSettings shadows[3] = {{}, {.5f, 1, 2, false, ShadowFilter::PoissonDisk}, {}};
  float polygonOffsetFactor = 1;
  float polygonOffsetUnits = 1;

  bool needs_light(DebugLight source) const {
    if (source == debugLight &&
        (debugView == DebugView::DiffuseOnly || debugView == DebugView::ShadowVisibility ||
         debugView == DebugView::ShadowDepth))
      return true;
    return source == DebugLight::Sun ? sunLight : source == DebugLight::Lamp ? lamp : spotlight;
  }

  // если выключена, то матрицы света единичные и не мешают
  // если включено, пойдёт игра со светом.
  bool lightgame = false;

  bool sunLight = true;    // бесконечно удалённый источник света
  bool lamp = false;       // точечный источник света
  bool spotlight = false;  // направленный

  //--------------BACKGROUND PARAMETRS--------------------
  // интенсивность фонового света
  float back_intensity = 0.200f;

  //--------------------------SUN--------------------------
  float sun_yaw = 70.0f;
  float sun_pitch = 12.0f;
  glm::vec3 sun_color = glm::vec3(1.0f, 1.0f, 1.0f);

  //---------------------------LAMP-----------------------
  // Координаты точечного света
  glm::vec3 point_light_pos = glm::vec3(2.0f, 2.0f, 2.0f);
  glm::vec3 lamp_color = glm::vec3(1.0f, 1.0f, 1.0f);

  //--------------SPOTLIGHT-------------------
  float spot_cutoff = 12.5f;        // Внутренний угол яркого конуса (в градусах)
  float spot_outer_cutoff = 17.5f;  // Внешний угол плавного затухания (в градусах)
  glm::vec3 spot_color = glm::vec3(1.0f, 1.0f, 1.0f);

  //--------------ОБЩИЕ СВОЙСТВА МАТЕРИАЛА----------------------------------
  float specular_intensity = 0.500f;  // Яркость бликов
  float shininess = 32.0f;            // Резкость блика (степень блеска)
  float diffuse_intensity = 0.800f;
};

}  // namespace visual_integrator