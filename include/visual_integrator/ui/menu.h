#pragma once
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include "visual_integrator/ui/lightmenu.h"
#include "visual_integrator/ui/SettingMenu.h"
#include "visual_integrator/ui/LightSettings.h"

namespace visual_integrator{

class Menu{
public:
  char strFunc[128] = "z - x^2 + y^2";
  char strArea[128] = "x^2 + y^2 < 4";

  bool startCalc = false;
  bool openDemoWind = false;
  bool openLightWind = false;

  bool changed = false;

  Menu() = default;
  ~Menu() = default;
  void Show();

  LightMenu lightmenu;
  SettingMenu settingmenu;

 private:
  static void HelpMarker(const char* desc);
};

}  // namespace visual_integrator

