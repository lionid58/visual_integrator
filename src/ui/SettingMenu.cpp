#include "visual_integrator/ui/SettingMenu.h"

namespace visual_integrator{

void SettingMenu::SettingShow() 
{
  ImGui::SliderFloat("Font size", &costom_fontSize, 10.0f, 64.0f, "%.0f");
}

float SettingMenu::GetNewMight() const{ return 375 + 16 * (costom_fontSize - 10); }

}  // namespace visual_integrator

