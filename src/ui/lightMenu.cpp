#include "visual_integrator/ui/lightMenu.h"
namespace visual_integrator {
namespace {
template <typename T>
bool choice(const char* label, T& value, const char* names) {
  int index = static_cast<int>(value);
  if (!ImGui::Combo(label, &index, names)) return false;
  value = static_cast<T>(index);
  return true;
}
bool diagnostics(LightSettings& l) {
  bool changed = false;
  if (ImGui::CollapsingHeader("Diagnostics")) {
    changed |= choice("View mode", l.debugView,
                      "Shaded\0Smooth normals\0Geometric normals\0Diffuse only\0Shadow "
                      "visibility\0Shadow depth\0Normal difference\0");
    changed |= choice("Light source", l.debugLight, "Sun\0Lamp\0Spotlight\0");
    ImGui::Checkbox("Wireframe overlay", &l.wireframeOverlay);
    ImGui::Checkbox("Disable shadows (shaded)", &l.disableShadows);
    if (ImGui::Button("Reset diagnostics")) {
      l.debugView = DebugView::Shaded;
      l.debugLight = DebugLight::Sun;
      l.disableShadows = l.wireframeOverlay = false;
      l.cubeFace = 0;
      changed = true;
    }
  }
  if (l.debugView == DebugView::ShadowDepth) {
    ImGui::SetNextWindowSize({360, 420}, ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Shadow depth")) {
      if (l.debugLight == DebugLight::Lamp)
        ImGui::Combo("Face", &l.cubeFace, "+X\0-X\0+Y\0-Y\0+Z\0-Z\0");
      float side = ImGui::GetContentRegionAvail().x;
      ImGui::Image((ImTextureID)(intptr_t)l.depthPreview, {side, side}, {0, 1}, {1, 0});
    }
    ImGui::End();
  }
  if (ImGui::CollapsingHeader("Shadow Settings (raster)")) {
    changed |= choice("Source", l.debugLight, "Sun\0Lamp\0Spotlight\0");
    int i = static_cast<int>(l.debugLight);
    auto& s = l.shadows[i];
    choice("Filter", s.filter, "PCF 5x5\0Poisson disk (16)\0");
    ImGui::SliderFloat("Radius (texels)", &s.filterRadius, 0, 5);
    ImGui::SliderFloat("Normal bias (texels)", &s.normalBias, 0, 4);
    if (i == 1)
      ImGui::SliderFloat("Depth bias (texels)", &s.depthBias, 0, 4);
    else {
      ImGui::SliderFloat("Depth bias", &s.depthBias, 0, .005f, "%.6f");
      ImGui::Checkbox("Receiver plane depth bias", &s.useRPDB);
      if (ImGui::TreeNode("Advanced (both 2D maps)")) {
        ImGui::SliderFloat("Polygon factor", &l.polygonOffsetFactor, 0, 5);
        ImGui::SliderFloat("Polygon units", &l.polygonOffsetUnits, 0, 10);
        ImGui::TreePop();
      }
    }
    if (ImGui::Button("Reset source settings")) s = LightSettings{}.shadows[i];
    if (i != 1 && ImGui::Button("Reset both polygon offsets")) {
      l.polygonOffsetFactor = 1;
      l.polygonOffsetUnits = 1;
    }
  }
  return changed;
}
}  // namespace

bool LightMenu::LightShow() {
  bool changed = diagnostics(*localLightsettings);
  changed |= ImGui::Checkbox("start light game", &localLightsettings->lightgame);
  auto& rt = localLightsettings->rays;
  if (ImGui::Checkbox("Enable Ray Tracing", &rt.enabled)) rt.error.clear();
  if (!rt.error.empty()) ImGui::TextWrapped("%s", rt.error.c_str());
  if (rt.enabled && localLightsettings->debugView != DebugView::Shaded)
    ImGui::TextWrapped("Ray tracing paused in diagnostic views.");
  if (ImGui::CollapsingHeader("Ray Tracing Settings")) {
    ImGui::SliderInt("Max bounces", &rt.bounces, 1, 8, "%d", ImGuiSliderFlags_AlwaysClamp);
    float scale = rt.scale * 100;
    if (ImGui::SliderFloat("Render scale", &scale, 25, 100, "%.0f%%", ImGuiSliderFlags_AlwaysClamp))
      rt.scale = scale / 100;
    if (ImGui::Button("Reset tracing settings")) {
      rt.bounces = 4;
      rt.scale = .75f;
    }
  }
  if (ImGui::CollapsingHeader("Surface Material")) {
    ImGui::TextDisabled("Ray tracing only");
    choice("Material", rt.type, "Metal\0Glass\0Stone\0");
    auto& m = rt.material();
    ImGui::ColorEdit3("Base color", &m.color.x);
    bool glass = rt.type == MaterialType::Glass;
    auto slider = [](const char* name, float& v, float min = 0, float max = 1) {
      ImGui::SliderFloat(name, &v, min, max, "%.2f", ImGuiSliderFlags_AlwaysClamp);
    };
    slider(glass ? "Fresnel strength" : "Reflectivity", m.reflection);
    if (glass) {
      slider("Transparency", m.transparency);
      slider("Refraction index", m.ior, 1, 2.5);
      slider("Absorption", m.absorption, 0, 3);
    }
    if (ImGui::Button("Reset material")) rt.reset_material();
  }
  //--------------BACKGROUND--------------------
  ImGui::SeparatorText("ENVIRONMENT");
  ImGui::ColorEdit3("Background", &localLightsettings->background.x);
  ImGui::Checkbox("Grid plane", &localLightsettings->show_grid);
  if (localLightsettings->show_grid) {
    ImGui::ColorEdit3("Plane color", &localLightsettings->plane_color.x);
    ImGui::ColorEdit3("Grid lines", &localLightsettings->grid_color.x);
  }
  // ImGui::Checkbox("background light", &localLightsettings->back_Light);
  ImGui::SliderFloat("intensity", &localLightsettings->back_intensity, 0.0f, 1.0f, "%.3f");

  //--------------LIGHT SOURCES (ВЫПАДАЮЩИЕ СПИСКИ)-------
  ImGui::SeparatorText("LIGHT SOURCES");

  if (ImGui::CollapsingHeader("Sun (Directional)")) {
    ImGui::Indent();
    changed |= ImGui::Checkbox("Enable Sun", &localLightsettings->sunLight);
    ImGui::ColorEdit3("Sun RGB", &localLightsettings->sun_color.x);
    changed |= ImGui::SliderFloat("Azimuth (yaw)", &localLightsettings->sun_yaw, -180.0f, 180.0f,
                                  "%.1f deg");
    changed |= ImGui::SliderFloat("Elevation (pitch)", &localLightsettings->sun_pitch, -89.0f,
                                  89.0f, "%.1f deg");
    ImGui::Unindent();
  }

  if (ImGui::CollapsingHeader("Point Cube (Lamp)")) {
    ImGui::Indent();
    changed |= ImGui::Checkbox("Enable Lamp", &localLightsettings->lamp);
    ImGui::ColorEdit3("Lamp RGB", &localLightsettings->lamp_color.x);
    changed |= ImGui::SliderFloat3("Cube Position", &localLightsettings->point_light_pos.x, -3.0f,
                                   3.0f, "%.1f");
    ImGui::Unindent();
  }

  if (ImGui::CollapsingHeader("Spotlight (Flashlight)")) {
    ImGui::Indent();
    changed |= ImGui::Checkbox("Enable Spotlight", &localLightsettings->spotlight);
    ImGui::ColorEdit3("Spot RGB", &localLightsettings->spot_color.x);
    changed |= ImGui::SliderFloat("Inner Angle", &localLightsettings->spot_cutoff, 1.0f, 45.0f,
                                  "%.1f deg");
    changed |= ImGui::SliderFloat("Outer Angle", &localLightsettings->spot_outer_cutoff, 1.0f,
                                  60.0f, "%.1f deg");

    // Защита: внешний угол конуса не должен быть меньше внутреннего
    if (localLightsettings->spot_outer_cutoff < localLightsettings->spot_cutoff) {
      localLightsettings->spot_outer_cutoff = localLightsettings->spot_cutoff + 0.5f;
    }
    ImGui::Unindent();
  }

  //--------------SURFACE / REFLECTION--------------------
  ImGui::SeparatorText("RASTER MATERIAL");
  ImGui::SliderFloat("diffuse intensity", &localLightsettings->diffuse_intensity, 0.0f, 2.0f,
                     "%.3f");
  ImGui::SliderFloat("specular intensity", &localLightsettings->specular_intensity, 0.0f, 2.0f,
                     "%.3f");
  ImGui::SliderFloat("shininess", &localLightsettings->shininess, 2.0f, 128.0f, "%.0f");

  return changed;
};

void LightMenu::SetLightData(LightSettings* light) { localLightsettings = light; }

}  // namespace visual_integrator