#include "visual_integrator/app.h"

namespace visual_integrator {

int run() 
{
    bool frameChange = true;
    bool prev_lightgame = false;
    LightSettings globalLightsettings;
    MeshParameters globalMeshPrameters;
    SliceSettings sliceSettings;

	Window window;
	Renderer renderer;
    renderer.SetLightData(&globalLightsettings);
    Menu menu;
    menu.lightmenu.SetLightData(&globalLightsettings);
    menu.SetMeshParams(&globalMeshPrameters);
    MeshBuilder meshbuilder;

	//glViewport(0, 0, framebuffer_width, framebuffer_height);
    renderer.SetVideoData();
    meshbuilder.SetMeshParams(&globalMeshPrameters);
    renderer.SetDefoultPos();
    renderer.SetSliceData(&sliceSettings);
    bool sliceChanged = false;
	while (!window.should_close()) 
	{
		// Start the Dear ImGui frame
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

		ImGuiIO& io = ImGui::GetIO();

        // Если курсор в окне И зажата левая кнопка мыши
        // да и по идее матрицы меняються только при движении мыши,
        // так что перестраивать матрицы мы тоже будет здесь
        if (!io.WantCaptureMouse)
        {
            if (globalLightsettings.lightgame)
            {
                //========== УПРАВЛЕНИЕ В РЕЖИМЕ СВЕТА ==========
                if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) 
                {
                    renderer.RotateCamera(io.MouseDelta.x, io.MouseDelta.y);
                    frameChange = true;
                }

                // Перемещение WASD + Space (вверх) + LeftShift (вниз)
                float forward = 0.0f, right = 0.0f, up = 0.0f;
                if (ImGui::IsKeyDown(ImGuiKey_W)) forward += 1.0f;
                if (ImGui::IsKeyDown(ImGuiKey_S)) forward -= 1.0f;
                if (ImGui::IsKeyDown(ImGuiKey_D)) right += 1.0f;
                if (ImGui::IsKeyDown(ImGuiKey_A)) right -= 1.0f;
                if (ImGui::IsKeyDown(ImGuiKey_Space)) up += 1.0f;
                if (ImGui::IsKeyDown(ImGuiKey_LeftShift)) up -= 1.0f;
                if (ImGui::IsKeyDown(ImGuiKey_Escape)) globalLightsettings.lightgame = false;

                if (forward != 0.0f || right != 0.0f || up != 0.0f) 
                {
                    renderer.MoveCamera(forward, right, up, io.DeltaTime);
                    frameChange = true;
                }
            }
            else
            {
                //========== УПРАВЛЕНИЕ В РЕЖИМЕ ПРОСМОТРА ==========
                if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
                {
                    renderer.RotateObject(io.MouseDelta.x, io.MouseDelta.y);
                    frameChange = true;
                }
                if (ImGui::IsMouseDown(ImGuiMouseButton_Right)) {
                  renderer.SetDefoultPos();
                  frameChange = true;
                }
                if (io.MouseWheel != 0)
                {
                    renderer.ZoomObject(io.MouseWheel);
                    frameChange = true;
                }
            }

        }

        if (globalLightsettings.lightgame != prev_lightgame)
        {
          frameChange = true;
          prev_lightgame = globalLightsettings.lightgame;
        }

        //window.HideMouse(globalLightsettings.lightgame);
        menu.Show(sliceSettings, meshbuilder.GetBounds(), sliceChanged);
        ImGui::Render();

        const auto [width, height] = window.framebuffer_size();
        frameChange = renderer.SetSize(width, height, menu.menuWinSize);

        if (frameChange || menu.changed )
        {
            renderer.BuildViewMatrixs();
            frameChange = false;
        }
        if (sliceChanged) {
          renderer.UpdateSliceData(meshbuilder.BuildSliceData(sliceSettings));
          sliceChanged = false;
        }

        renderer.render_frame();

		// этот ништяк нужен, чтобы рисовать UI
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

		if (menu.startCalc)
		{
          meshbuilder.SetSurface(menu.strFunc);
          meshbuilder.SetArea(menu.strArea);
          meshbuilder.Build();

          renderer.UpdateMesh(meshbuilder.GetVertices(), meshbuilder.GetIndices());
          renderer.UpdateProjXY(meshbuilder.GetProjXYVertices());
          renderer.UpdateProjXZ(meshbuilder.GetProjXZVertices());
          renderer.UpdateProjYZ(meshbuilder.GetProjYZVertices());
          
          renderer.FitCameraToBounds(meshbuilder.GetBounds());

          const auto& b = meshbuilder.GetBounds();
          sliceSettings.fixedX = (b.mathMin.x + b.mathMax.x) * 0.5f;
          sliceSettings.fixedY = (b.mathMin.y + b.mathMax.y) * 0.5f;
          if (sliceSettings.axis == 0) {
            sliceSettings.range[0] = b.mathMin.x;
            sliceSettings.range[1] = b.mathMax.x;
          } else if (sliceSettings.axis == 1) {
            sliceSettings.range[0] = b.mathMin.y;
            sliceSettings.range[1] = b.mathMax.y;
          } else {
            sliceSettings.range[0] = std::min(0.0f, b.mathMin.z);
            sliceSettings.range[1] = std::max(0.0f, b.mathMax.z);
          }
          sliceSettings.currentPos = (sliceSettings.range[0] + sliceSettings.range[1]) * 0.5f;
          renderer.UpdateSliceData(meshbuilder.BuildSliceData(sliceSettings));

          renderer.SetDefoultPos();
          frameChange = true;
          menu.startCalc = false; 
		}

		window.swap_buffers();
		window.poll_events();
	}

	return 0;
}

}  // namespace visual_integrator
