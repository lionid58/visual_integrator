#pragma once
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include "visual_integrator/mathcore/meshParameters.h"
#include "visual_integrator/ui/LightSettings.h"
#include "visual_integrator/ui/SettingMenu.h"
#include "visual_integrator/ui/lightMenu.h"

namespace visual_integrator {

class Menu {
 public:
  char strFunc[128] = "y^2 - x^2";
  char strArea[128] = "x^2 + y^2 < 4";

  bool startCalc = false;
  bool openDemoWind = false;
  bool openLightWind = false;

  bool changed = false;

  int menuWinSize;

  Menu() = default;
  ~Menu() = default;
  void SetMeshParams(MeshParameters* meshParams);
  void Show();

  LightMenu lightmenu;
  SettingMenu settingmenu;

 private:
  MeshParameters* localMeshParams = nullptr;
  static void HelpMarker(const char* desc);
};

}  // namespace visual_integrator
