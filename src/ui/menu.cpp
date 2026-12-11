#include "visual_integrator/ui/menu.h"
namespace visual_integrator {


void Menu::Show(SliceSettings& slice, const MeshBounds& bounds, bool& sliceChanged)
{

	if (openDemoWind) ImGui::ShowDemoWindow();

    // здесь мы узнаём параметры окна
 	const ImGuiViewport* viewport = ImGui::GetMainViewport();
	// Set menu window on the loeft side
	// and set constant wight
    menuWinSize = settingmenu.GetNewMight();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(ImVec2(menuWinSize, viewport->WorkSize.y));

    bool isMenuOpen = ImGui::Begin("Menu");
    changed = false; 
    if (!isMenuOpen)
    {
        menuWinSize = 0;
        changed = true;
    }
      

    ImGui::PushFont(NULL, settingmenu.costom_fontSize);
    // чтобы флаг не оставался вечно равным true припереключении со вкладки light game

    if (ImGui::BeginTabBar("MainTabBar"))
    {
        if (ImGui::BeginTabItem("Math & Grid"))
        {
            //--------------FUNCTION AND AREA-------------
            ImGui::SeparatorText("FUNCTION AND AREA");
            // field for entering a function:
            ImGui::Text("Function f(x, y) = z");
            // make text field use all width of menu
            ImGui::SetNextItemWidth(-1.0f);
            // ##_name that way we don't make label on the left side
            ImGui::InputText("##func_input", strFunc, IM_COUNTOF(strFunc));

            ImGui::Text("Area:");
            ImGui::InputTextMultiline("##label", strArea, IM_COUNTOF(strArea),
                                      ImVec2(-1.0f, 120.0f));

            //--------------VOXEL GRID--------------------
            ImGui::SeparatorText("GRID");
            ImGui::SliderInt("Count of mesh node", &(localMeshParams->CountNodes), 8, 256);
            ImGui::SliderFloat2("X section", localMeshParams->x_section, -5.0, 5.0f, NULL, 0);
            ImGui::SliderFloat2("Y section", localMeshParams->y_section, -5.0, 5.0f, NULL, 0);

            //--------------ANIMATION PARAMS--------------
            //ImGui::SeparatorText("Name It later");
            //ImGui::SetNextItemWidth(-1.0);
            //ImGui::ProgressBar(-1.0f * (float)ImGui::GetTime(), ImVec2(0.0f, 0.0f), "In develop...");
            ImGui::SeparatorText("3D SLICE & PARALLELEPIPED");
            if (ImGui::Checkbox("Enable Slice", &slice.enabled)) {
              sliceChanged = true;
            }

            if (slice.enabled) {
              ImGui::Text("Axis:");
              ImGui::SameLine();
              if (ImGui::RadioButton("X", &slice.axis, 0)) {
                slice.range[0] = bounds.mathMin.x;
                slice.range[1] = bounds.mathMax.x;
                slice.currentPos = (slice.range[0] + slice.range[1]) * 0.5f;
                sliceChanged = true;
              }
              ImGui::SameLine();
              if (ImGui::RadioButton("Y", &slice.axis, 1)) {
                slice.range[0] = bounds.mathMin.y;
                slice.range[1] = bounds.mathMax.y;
                slice.currentPos = (slice.range[0] + slice.range[1]) * 0.5f;
                sliceChanged = true;
              }
              ImGui::SameLine();
              if (ImGui::RadioButton("Z", &slice.axis, 2)) {
                slice.range[0] = std::min(0.0f, bounds.mathMin.z);
                slice.range[1] = std::max(0.0f, bounds.mathMax.z);
                slice.currentPos = (slice.range[0] + slice.range[1]) * 0.5f;
                sliceChanged = true;
              }

              if (ImGui::InputFloat2("Range [a, b]", slice.range)) {
                if (slice.range[0] > slice.range[1]) std::swap(slice.range[0], slice.range[1]);
                slice.currentPos = std::clamp(slice.currentPos, slice.range[0], slice.range[1]);
                sliceChanged = true;
              }

              if (ImGui::SliderFloat("Point on range", &slice.currentPos, slice.range[0],
                                     slice.range[1])) {
                sliceChanged = true;
              }

              if (slice.axis != 0) {
                if (ImGui::SliderFloat("X pos", &slice.fixedX, bounds.mathMin.x,
                                       bounds.mathMax.x)) {
                  sliceChanged = true;
                }
              }
              if (slice.axis != 1) {
                if (ImGui::SliderFloat("Y pos", &slice.fixedY, bounds.mathMin.y,
                                       bounds.mathMax.y)) {
                  sliceChanged = true;
                }
              }

              if (ImGui::SliderFloat("Box width", &slice.boxWidth, 0.05f, 2.0f)) {
                sliceChanged = true;
              }

              ImGui::Text("Height z = %.3f | Volume ~ %.3f", slice.evaluatedZ,
                          slice.boxWidth * slice.boxWidth * std::abs(slice.evaluatedZ));
            }
            //--------------DELETE LATER------------------
            ImGui::SeparatorText("DELETE LATER");
            ImGui::Checkbox("Demo window", &openDemoWind);

            //--------------BUTTON------------------
            if (ImGui::Button("start")) {
              startCalc = true;
            }

            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Light game"))
        {
          changed = lightmenu.LightShow();
          ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Settings"))
        {
          settingmenu.SettingShow();
          ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    ImGui::PopFont();
    ImGui::End();
}

void Menu::HelpMarker(const char* desc)
{
  ImGui::TextDisabled("(?)");
  if (ImGui::BeginItemTooltip())
  {
    ImGui::PushTextWrapPos(ImGui::GetFontSize() * 35.0f);
    ImGui::TextUnformatted(desc);
    ImGui::PopTextWrapPos();
    ImGui::EndTooltip();
  }
}

void Menu::SetMeshParams(MeshParameters* meshParams) { localMeshParams = meshParams; }

}  // namespace visual_integrator