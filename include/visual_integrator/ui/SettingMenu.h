#pragma once
#include <imgui.h>

namespace visual_integrator {

class SettingMenu {
 public:
  SettingMenu() = default;
  ~SettingMenu() = default;
  void SettingShow();

  float costom_fontSize = 15.0f;

  float GetNewMight() const;
};

}  // namecostom_space visual_integrator