#pragma once
#include <glad/glad.h>

#include <algorithm>
#include <cmath>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "visual_integrator/rendering/meshbounds.h"
#include "visual_integrator/rendering/proj2DFrame.h"
#include "visual_integrator/ui/LightSettings.h"
#include "visual_integrator/ui/SliceSettings.h"

namespace visual_integrator {

class RayTracingRenderer;
class Renderer {
 public:
  // Requires a current OpenGL context that outlives this renderer.
  Renderer();
  ~Renderer();

  void render_frame() const;
  bool SetSize(int framebuffer_width, int framebuffer_height, int menuSize);
  void SetDefoultPos();
  // вот так мы связываем меню и рендер
  void SetLightData(LightSettings* light);
  void SetVideoData();
  void UpdateMesh(const std::vector<float>& vertices,
                  const std::vector<unsigned int>& indices);
  void render_frame() const;
  void SetSize(int framebuffer_width, int framebuffer_height, int menuSize);
  void SetDefoultPos();
  // вот так мы связываем меню и рендер
  void SetLightData(LightSettings* light);
  void SetVideoData();
  void UpdateMesh(std::span<const float> vertices,
                  std::span<const unsigned int> indices);

  unsigned int BuildShader(const char* vertexPath, const char* fragmentPath);
  void BuildViewMatrixs();
  void RotateObject(float delta_x, float delta_y);
  void ZoomObject(float delta_z);
  void RenderLightGame() const;

  // Управление свободной камерой для режима Light Game
  void MoveCamera(float forward, float right, float up, float dt);
  void RotateCamera(float deltaX, float deltaY);
  void FitCameraToBounds(const MeshBounds& bounds);

  // проекции 2Д
  void UpdateProjXY(const std::vector<float>& vertices);
  void UpdateProjXZ(const std::vector<float>& vertices);
  void UpdateProjYZ(const std::vector<float>& vertices);

  // 3Д сечение
  void SetSliceData(SliceSettings* slice);
  void UpdateSliceData(const SliceRenderData& data);
  // проекции 2Д
  void UpdateProjXY(const std::vector<float>& vertices);

 private:
  std::unique_ptr<RayTracingRenderer> rays;
  LightSettings* localLightsettings = nullptr;

  /*
  // VAO - ?
  // VBO - vertices buffer object
  // EBO - element buffer object
  */
  unsigned int VAO, VBO, EBO, basicshaderProgram, lightshaderProgram,
      shadowShaderProgram;
  // это для осей координат и источника света
  unsigned int axes_VAO, axes_VBO, lightSourse_VAO, lightSourse_VBO;

  int screenWidth{}, screenHeight{}, vertexCount = 0;
  // матрица накопления вращения
  glm::mat4 rotMatrix = glm::mat4(1.0f);
  // MVP матрицы - это произведение матрц модели * взгляда * проекции
  glm::mat4 main_MVP, axes_MVP, lightSourse_MVP, sunSourse_MVP;
  // mainModel
  glm::mat4 mainModel;
  //
  glm::vec3 activeCamera;
  // расстояние от камеры
  float distance = 2.0f;
  void InitAxes();
  void RenderAxes() const;

  void InitLightSource();
  void RenderLightSource() const;

  // Параметры свободной камеры
  glm::vec3 cameraPos = glm::vec3(2.0f, 2.0f, 2.0f);
  glm::vec3 cameraFront = glm::vec3(0.0f, 0.0f, -1.0f);
  glm::vec3 cameraUp = glm::vec3(0.0f, 1.0f, 0.0f);
  float yaw = -90.0f;  // взгляд вдоль -Z
  float pitch = 0.0f;

  //============== Тени =======================
  static const unsigned int SHADOW_WIDTH = 2048;
  static const unsigned int SHADOW_HEIGHT = 2048;
  unsigned int depthMapFBO[3];
  unsigned int depthMap[3];
  glm::mat4 lightSpaceMatrix[3]{glm::mat4(1), glm::mat4(1), glm::mat4(1)};

  unsigned int shadowSamplers[3]{};
  unsigned int previewProgram{}, previewFramebuffer{}, previewTexture{};
  glm::vec3 activeFront;
  void render_depth_preview() const;
  void InitShadowMap();
  void RenderShadowPass() const;

  glm::vec3 objectCenter = glm::vec3(0.0f);
  float objectRadius = 1.0f;
  float defaultDistance = 2.0f;
  float minDistance = 0.5f;
  float zoomStep = 0.2f;
  float fovDegrees = 60.0f;
  float zNear = 0.1f;
  float zFar = 10000.0f;
  glm::vec3 objectCenter = glm::vec3(0.0f);
  float objectRadius = 1.0f;
  float defaultDistance = 2.0f;
  float minDistance = 0.5f;
  float zoomStep = 0.2f;
  float fovDegrees = 60.0f;
  float zNear = 0.1f;
  float zFar = 100.0f;

  // Карта теней для Лампы
  static const unsigned int POINT_SHADOW_SIZE = 1024;
  unsigned int pointShadowShaderProgram = 0;
  unsigned int pointDepthFBO = 0;
  unsigned int depthCubemap = 0;
  glm::mat4 pointShadowMatrices[6];
  float pointShadowFarPlane = 25.0f;

  void InitPointShadowMap();
  // рисование проекций
  int menuWinWidth{};
  int projWinWidth;
  void RenderProjection() const;

  Proj2DFrame projFrames[3];
  void UpdateProjFrames(const MeshBounds& bounds);

  unsigned int projAxes_VAO, projAxes_VBO;
  void InitProjAxes();

  // XY
  unsigned int projXY_VAO = 0, projXY_VBO = 0;
  int projXYVertexCount = 0;
  void InitProjXY();

  // Глобальные оси координат
  unsigned int worldGrid_VAO, worldGrid_VBO;
  void InitWorldGrid();
  GLsizei worldGridVertexCount = 0;  // число вершин серой сетки
  GLsizei worldAxesVertexCount =
      0;  // число вершин цветных осей + стрелок + засечек
  void RebuildWorldGrid(const MeshBounds& bounds);

  // 3Д сечение
  SliceSettings* localSliceSettings = nullptr;
  unsigned int slice3D_VAO = 0, slice3D_VBO = 0;
  int slice3DVertexCount = 0;

  unsigned int sliceProj_VAO[3] = {0, 0, 0};
  unsigned int sliceProj_VBO[3] = {0, 0, 0};
  int sliceProjVertexCount[3] = {0, 0, 0};

  void InitLineBuffer(unsigned int& vao, unsigned int& vbo);
  void UploadLineBuffer(unsigned int vao, unsigned int vbo,
                        const std::vector<float>& vertices, int& outCount);
  void InitSliceBuffers();

  unsigned int projXZ_VAO = 0, projXZ_VBO = 0;
  int projXZVertexCount = 0;

  unsigned int projYZ_VAO = 0, projYZ_VBO = 0;
  int projYZVertexCount = 0;
  // XY
  unsigned int projXY_VAO = 0, projXY_VBO = 0;
  int projXYVertexCount = 0;
  void InitProjXY();
};

}  // namespace visual_integrator
