#include "visual_integrator/rendering/renderer.h"

#include "ray_renderer.h"
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <system_error>

namespace visual_integrator {
namespace {

std::filesystem::path executable_directory() {
#ifdef _WIN32
  std::wstring buffer(260, L'\0');
  for (;;) {
    const auto length = GetModuleFileNameW(nullptr, buffer.data(),
                                           static_cast<DWORD>(buffer.size()));
    if (length == 0) {
      throw std::system_error(GetLastError(), std::system_category(),
                              "GetModuleFileNameW");
    }
    if (length < buffer.size()) {
      buffer.resize(length);
      return std::filesystem::path(buffer).parent_path();
    }
    buffer.resize(buffer.size() * 2);
  }
#elif defined(__linux__)
  return std::filesystem::read_symlink("/proc/self/exe").parent_path();
#else
  return std::filesystem::current_path();
#endif
}

std::string read_shader(const std::filesystem::path& path) {
  std::ifstream input(path);
  if (!input) {
    throw std::runtime_error("Cannot open shader file: " + path.string());
  }
  std::ostringstream source;
  if (!(source << input.rdbuf())) {
    throw std::runtime_error("Cannot read shader file: " + path.string());
  }
  return source.str();
}

}  // namespace

Renderer::Renderer() {
  if (!gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress))) {
    throw std::runtime_error("Failed to load OpenGL");
  }
  rays = std::make_unique<RayTracingRenderer>();
  // Шейдеров несколько, так что собиаем их в конструкторе
  basicshaderProgram =
      BuildShader("shaders/shader.vert", "shaders/shader.frag");
  lightshaderProgram =
      BuildShader("shaders/lightshader.vert", "shaders/lightshader.frag");
  shadowShaderProgram =
      BuildShader("shaders/shadow.vert", "shaders/shadow.frag");
  pointShadowShaderProgram =
      BuildShader("shaders/point_shadow.vert", "shaders/point_shadow.frag");

  // эта строка отвечает за обработку глубины
  glEnable(GL_DEPTH_TEST);
  // обработка мыши находиться в window.cpp

  /* так как функции GlGen... именно создают новые буферы
  // их надо вынести в конструкто, а иначе при обновления массива vertex[]
  // мы каждый раз будем генерить новый буфер, не удаляя старый
  // в общем это нужно от утечек памяти
  //
  // Да и обьяснения формата данных всегда одно и тоже,
  // отчего это тоже будет здесь.
  */

  // glGenVertexArrays — generate vertex array object names
  glGenVertexArrays(1, &VAO);
  glBindVertexArray(VAO);

  // glGenBuffers — generate buffer object names
  glGenBuffers(1, &VBO);
  glBindBuffer(GL_ARRAY_BUFFER, VBO);

  glGenBuffers(1, &EBO);
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
  // далее мы обьясняем видеокарте что значат переданные файлы:
  // ---первые три числа это КООРДИНАТЫ В ПРОСТРАНСТВЧЕ
  // ---оставшиеся это цвет
  // position
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 9 * sizeof(float), (void*)0);
  glEnableVertexAttribArray(0);
  // color
  glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 9 * sizeof(float),
                        (void*)(3 * sizeof(float)));
  glEnableVertexAttribArray(1);
  // point normals
  glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, 9 * sizeof(float),
                        (void*)(6 * sizeof(float)));
  glEnableVertexAttribArray(2);

  InitAxes();
  InitWorldGrid();
  RebuildWorldGrid(MeshBounds{});

  InitLightSource();
  InitShadowMap();
  InitPointShadowMap();

  InitProjAxes();
  InitProjXY();

  InitSliceBuffers();
}
Renderer::~Renderer() {
  glDeleteVertexArrays(1, &VAO);
  glDeleteBuffers(1, &VBO);
  glDeleteBuffers(1, &EBO);

  glDeleteVertexArrays(1, &axes_VAO);
  glDeleteBuffers(1, &axes_VBO);

  glDeleteVertexArrays(1, &lightSourse_VAO);
  glDeleteBuffers(1, &lightSourse_VBO);

  glDeleteProgram(basicshaderProgram);
  glDeleteProgram(lightshaderProgram);

  glDeleteFramebuffers(3, depthMapFBO);
  glDeleteTextures(3, depthMap);
  glDeleteProgram(shadowShaderProgram);

  glDeleteFramebuffers(1, &pointDepthFBO);
  glDeleteTextures(1, &depthCubemap);
  glDeleteProgram(pointShadowShaderProgram);

  // 2Д проекции
  glDeleteVertexArrays(1, &projAxes_VAO);
  glDeleteBuffers(1, &projAxes_VBO);

  glDeleteVertexArrays(1, &projXY_VAO);
  glDeleteBuffers(1, &projXY_VBO);

  // Глобальные оси координат
  glDeleteVertexArrays(1, &worldGrid_VAO);
  glDeleteBuffers(1, &worldGrid_VBO);

  // 3Д сечение
  glDeleteVertexArrays(1, &slice3D_VAO);
  glDeleteBuffers(1, &slice3D_VBO);
  glDeleteVertexArrays(3, sliceProj_VAO);
  glDeleteBuffers(3, sliceProj_VBO);

  glDeleteVertexArrays(1, &projXZ_VAO);
  glDeleteBuffers(1, &projXZ_VBO);

  glDeleteVertexArrays(1, &projYZ_VAO);
  glDeleteBuffers(1, &projYZ_VBO);
}

void Renderer::InitAxes() {
  float axesVertices[] = {
      // Ось X
      0.0f,
      0.0f,
      0.0f,
      1.0f,
      0.0f,
      0.0f,
      1.0f,
      0.0f,
      0.0f,
      1.0f,
      0.0f,
      0.0f,
      // стрелочки
      1.0f,
      0.0f,
      0.0f,
      1.0f,
      0.0f,
      0.0f,
      0.8f,
      0.2f,
      0.0f,
      1.0f,
      0.0f,
      0.0f,
      1.0f,
      0.0f,
      0.0f,
      1.0f,
      0.0f,
      0.0f,
      0.8f,
      -0.2f,
      0.0f,
      1.0f,
      0.0f,
      0.0f,
      // буковка
      1.15f,
      -0.15f,
      0.0f,
      1.0f,
      0.0f,
      0.0f,
      1.35f,
      0.15f,
      0.0f,
      1.0f,
      0.0f,
      0.0f,
      1.15f,
      0.15f,
      0.0f,
      1.0f,
      0.0f,
      0.0f,
      1.35f,
      -0.15f,
      0.0f,
      1.0f,
      0.0f,
      0.0f,

      // Ось Y
      0.0f,
      0.0f,
      0.0f,
      0.0f,
      1.0f,
      0.0f,
      0.0f,
      1.0f,
      0.0f,
      0.0f,
      1.0f,
      0.0f,
      // стрелочки
      0.0f,
      1.0f,
      0.0f,
      0.0f,
      1.0f,
      0.0f,
      0.2f,
      0.8f,
      0.0f,
      0.0f,
      1.0f,
      0.0f,
      0.0f,
      1.0f,
      0.0f,
      0.0f,
      1.0f,
      0.0f,
      -0.2f,
      0.8f,
      0.0f,
      0.0f,
      1.0f,
      0.0f,
      // буковка
      0.0f,
      1.10f,
      0.0f,
      0.0f,
      1.0f,
      0.0f,
      0.0f,
      1.25f,
      0.0f,
      0.0f,
      1.0f,
      0.0f,
      0.0f,
      1.25f,
      0.0f,
      0.0f,
      1.0f,
      0.0f,
      -0.1f,
      1.40f,
      0.0f,
      0.0f,
      1.0f,
      0.0f,
      0.0f,
      1.25f,
      0.0f,
      0.0f,
      1.0f,
      0.0f,
      0.1f,
      1.40f,
      0.0f,
      0.0f,
      1.0f,
      0.0f,

      // Ось Z
      0.0f,
      0.0f,
      0.0f,
      0.0f,
      0.0f,
      1.0f,
      0.0f,
      0.0f,
      1.0f,
      0.0f,
      0.0f,
      1.0f,
      // стрелочки
      0.0f,
      0.0f,
      1.0f,
      0.0f,
      0.0f,
      1.0f,
      0.0f,
      0.2f,
      0.8f,
      0.0f,
      0.0f,
      1.0f,
      0.0f,
      0.0f,
      1.0f,
      0.0f,
      0.0f,
      1.0f,
      0.0f,
      -0.2f,
      0.8f,
      0.0f,
      0.0f,
      1.0f,
      // буковки не будет
  };

  glGenVertexArrays(1, &axes_VAO);
  glBindVertexArray(axes_VAO);

  // glGenBuffers — generate buffer object names
  glGenBuffers(1, &axes_VBO);
  glBindBuffer(GL_ARRAY_BUFFER, axes_VBO);
  // эти строки передают данные на видеокарту
  // это вершины в локальных координатах
  glBufferData(GL_ARRAY_BUFFER, sizeof(axesVertices), axesVertices,
               GL_STATIC_DRAW);

  // далее мы обьясняем видеокарте что значат переданные файлы:
  // ---первые три числа это КООРДИНАТЫ В ПРОСТРАНСТВЧЕ
  // ---оставшиеся это цвет
  // position
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
  glEnableVertexAttribArray(0);
  // color
  glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float),
                        (void*)(3 * sizeof(float)));
  glEnableVertexAttribArray(1);
}
void Renderer::InitLightSource() {
  float y = 0, z = 0, x = 0;
  float LSVertices[] = {
      // Лицевая грань (z = 0.1f)
      x - 0.1f, y - 0.1f, z + 0.1f, 1.0f, 1.0f, 1.0f, x + 0.1f, y - 0.1f,
      z + 0.1f, 1.0f, 1.0f, 1.0f, x + 0.1f, y + 0.1f, z + 0.1f, 1.0f, 1.0f,
      1.0f, x + 0.1f, y + 0.1f, z + 0.1f, 1.0f, 1.0f, 1.0f, x - 0.1f, y + 0.1f,
      z + 0.1f, 1.0f, 1.0f, 1.0f, x - 0.1f, y - 0.1f, z + 0.1f, 1.0f, 1.0f,
      1.0f,

      // Задняя грань (z = -0.1f)
      x - 0.1f, y - 0.1f, z - 0.1f, 1.0f, 1.0f, 1.0f, x + 0.1f, y - 0.1f,
      z - 0.1f, 1.0f, 1.0f, 1.0f, x + 0.1f, y + 0.1f, z - 0.1f, 1.0f, 1.0f,
      1.0f, x + 0.1f, y + 0.1f, z - 0.1f, 1.0f, 1.0f, 1.0f, x - 0.1f, y + 0.1f,
      z - 0.1f, 1.0f, 1.0f, 1.0f, x - 0.1f, y - 0.1f, z - 0.1f, 1.0f, 1.0f,
      1.0f,

      // Левая грань (x = -0.1f)
      x - 0.1f, y + 0.1f, z + 0.1f, 1.0f, 1.0f, 1.0f, x - 0.1f, y + 0.1f,
      z - 0.1f, 1.0f, 1.0f, 1.0f, x - 0.1f, y - 0.1f, z - 0.1f, 1.0f, 1.0f,
      1.0f, x - 0.1f, y - 0.1f, z - 0.1f, 1.0f, 1.0f, 1.0f, x - 0.1f, y - 0.1f,
      z + 0.1f, 1.0f, 1.0f, 1.0f, x - 0.1f, y + 0.1f, z + 0.1f, 1.0f, 1.0f,
      1.0f,

      // Правая грань (x = 0.1f)
      x + 0.1f, y + 0.1f, z + 0.1f, 1.0f, 1.0f, 1.0f, x + 0.1f, y + 0.1f,
      z - 0.1f, 1.0f, 1.0f, 1.0f, x + 0.1f, y - 0.1f, z - 0.1f, 1.0f, 1.0f,
      1.0f, x + 0.1f, y - 0.1f, z - 0.1f, 1.0f, 1.0f, 1.0f, x + 0.1f, y - 0.1f,
      z + 0.1f, 1.0f, 1.0f, 1.0f, x + 0.1f, y + 0.1f, z + 0.1f, 1.0f, 1.0f,
      1.0f,

      // Нижняя грань (y = -0.1f)
      x - 0.1f, y - 0.1f, z - 0.1f, 1.0f, 1.0f, 1.0f, x + 0.1f, y - 0.1f,
      z - 0.1f, 1.0f, 1.0f, 1.0f, x + 0.1f, y - 0.1f, z + 0.1f, 1.0f, 1.0f,
      1.0f, x + 0.1f, y - 0.1f, z + 0.1f, 1.0f, 1.0f, 1.0f, x - 0.1f, y - 0.1f,
      z + 0.1f, 1.0f, 1.0f, 1.0f, x - 0.1f, y - 0.1f, z - 0.1f, 1.0f, 1.0f,
      1.0f,

      // Верхняя грань (y = 0.1f)
      x - 0.1f, y + 0.1f, z - 0.1f, 1.0f, 1.0f, 1.0f, x + 0.1f, y + 0.1f,
      z - 0.1f, 1.0f, 1.0f, 1.0f, x + 0.1f, y + 0.1f, z + 0.1f, 1.0f, 1.0f,
      1.0f, x + 0.1f, y + 0.1f, z + 0.1f, 1.0f, 1.0f, 1.0f, x - 0.1f, y + 0.1f,
      z + 0.1f, 1.0f, 1.0f, 1.0f, x - 0.1f, y + 0.1f, z - 0.1f, 1.0f, 1.0f,
      1.0f};

  glGenVertexArrays(1, &lightSourse_VAO);
  glBindVertexArray(lightSourse_VAO);

  // glGenBuffers — generate buffer object names
  glGenBuffers(1, &lightSourse_VBO);
  glBindBuffer(GL_ARRAY_BUFFER, lightSourse_VBO);
  // эти строки передают данные на видеокарту
  // это вершины в локальных координатах
  glBufferData(GL_ARRAY_BUFFER, sizeof(LSVertices), LSVertices, GL_STATIC_DRAW);

  // далее мы обьясняем видеокарте что значат переданные файлы:
  // ---первые три числа это КООРДИНАТЫ В ПРОСТРАНСТВЧЕ
  // ---оставшиеся это цвет
  // position
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
  glEnableVertexAttribArray(0);
  // color
  glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float),
                        (void*)(3 * sizeof(float)));
  glEnableVertexAttribArray(1);
}
void Renderer::InitProjAxes() {
  float projaxesVertices[] = {
      // Горизонтальная ось (-1..1)
      -1.0f, 0.0f, 0.0f, 0.75f, 0.75f, 0.75f, 1.0f, 0.0f, 0.0f, 0.75f, 0.75f,
      0.75f,
      // Стрелка горизонтальной оси (вправо)
      1.0f, 0.0f, 0.0f, 0.75f, 0.75f, 0.75f, 0.91f, 0.07f, 0.0f, 0.75f, 0.75f,
      0.75f, 1.0f, 0.0f, 0.0f, 0.75f, 0.75f, 0.75f, 0.91f, -0.07f, 0.0f, 0.75f,
      0.75f, 0.75f,
      // Стрелка вертикальной оси (влево)
      -1.0f, 0.0f, 0.0f, 0.75f, 0.75f, 0.75f, -0.91f, 0.07f, 0.0f, 0.75f, 0.75f,
      0.75f, -1.0f, 0.0f, 0.0f, 0.75f, 0.75f, 0.75f, -0.91f, -0.07f, 0.0f,
      0.75f, 0.75f, 0.75f,

      // Вертикальная ось (-1..1)
      0.0f, -1.0f, 0.0f, 0.75f, 0.75f, 0.75f, 0.0f, 1.0f, 0.0f, 0.75f, 0.75f,
      0.75f,
      // Стрелка вертикальной оси (вверх)
      0.0f, 1.0f, 0.0f, 0.75f, 0.75f, 0.75f, 0.07f, 0.91f, 0.0f, 0.75f, 0.75f,
      0.75f, 0.0f, 1.0f, 0.0f, 0.75f, 0.75f, 0.75f, -0.07f, 0.91f, 0.0f, 0.75f,
      0.75f, 0.75f,
      // Стрелка вертикальной оси (вниз)
      0.0f, -1.0f, 0.0f, 0.75f, 0.75f, 0.75f, 0.07f, -0.91f, 0.0f, 0.75f, 0.75f,
      0.75f, 0.0f, -1.0f, 0.0f, 0.75f, 0.75f, 0.75f, -0.07f, -0.91f, 0.0f,
      0.75f, 0.75f, 0.75f};

  glGenVertexArrays(1, &projAxes_VAO);
  glBindVertexArray(projAxes_VAO);

  // glGenBuffers — generate buffer object names
  glGenBuffers(1, &projAxes_VBO);
  glBindBuffer(GL_ARRAY_BUFFER, projAxes_VBO);
  // эти строки передают данные на видеокарту
  // это вершины в локальных координатах
  glBufferData(GL_ARRAY_BUFFER, sizeof(projaxesVertices), projaxesVertices,
               GL_STATIC_DRAW);

  // далее мы обьясняем видеокарте что значат переданные файлы:
  // ---первые три числа это КООРДИНАТЫ В ПРОСТРАНСТВЧЕ
  // ---оставшиеся это цвет
  // position
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
  glEnableVertexAttribArray(0);
  // color
  glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float),
                        (void*)(3 * sizeof(float)));
  glEnableVertexAttribArray(1);
}
void Renderer::InitProjXY() {
  glGenVertexArrays(1, &projXY_VAO);
  glBindVertexArray(projXY_VAO);

  glGenBuffers(1, &projXY_VBO);
  glBindBuffer(GL_ARRAY_BUFFER, projXY_VBO);

  // Position
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
  glEnableVertexAttribArray(0);
  // color
  glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float),
                        (void*)(3 * sizeof(float)));
  glEnableVertexAttribArray(1);

  glBindVertexArray(0);
}

void Renderer::render_frame() {
  auto& settings = *localLightsettings;
  int x = settings.lightgame ? 0 : menuWinWidth;
  int w = screenWidth - x - (settings.lightgame ? 0 : projWinWidth);
  if (screenHeight <= 0 || w <= 0) return;
  glm::vec3 bg = settings.background *
                 (settings.lightgame ? settings.back_intensity : 1.f);
  glClearColor(bg.x, bg.y, bg.z, 1);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  bool trace = settings.rays.enabled && settings.debugView == DebugView::Shaded;
  if (trace) {
    try {
      rays->draw(*this, settings, main_MVP, mainModel, activeCamera,
                 activeFront, {x, 0, w, screenHeight}, bg);
      settings.rays.error.clear();
    } catch (const std::exception& e) {
      glBindFramebuffer(GL_FRAMEBUFFER, 0);
      glActiveTexture(GL_TEXTURE0);
      settings.rays.error = e.what();
      settings.rays.enabled = trace = false;
    }
  }
  if (!trace) {
    if ((settings.debugView == DebugView::Shaded && !settings.disableShadows) ||
        settings.debugView == DebugView::ShadowVisibility ||
        settings.debugView == DebugView::ShadowDepth)
      RenderShadowPass();
    if (settings.debugView == DebugView::ShadowDepth) render_depth_preview();
    glViewport(x, 0, w, screenHeight);
    if (settings.show_grid && settings.debugView == DebugView::Shaded) {
      glBindVertexArray(VAO);
      try {
        rays->draw_grid(*this, settings, main_MVP, mainModel, bg);
      } catch (const std::exception& e) {
        settings.show_grid = false;
        settings.rays.error = e.what();
      }
    }
  }
  if (!trace || settings.wireframeOverlay) {
    int uni_MVP = 0, uni_model = 0;

    glUseProgram(lightshaderProgram);

    // эта строка ищет строку MVP в таблице шейдеров, чтобы туда отправить
    // матрицы, так как эта строка одинакова, то будем искать её один раз
    uni_MVP = glGetUniformLocation(lightshaderProgram, "MVP");
    uni_model = glGetUniformLocation(lightshaderProgram, "model");
    RenderLightGame();
    // рисуем основную штуку:
    // отправляем нужные матрицы свободные или орбитные
    // свободная - управление на WASD
    // орбитная - только вокруг обьекта

    glUniformMatrix4fv(uni_model, 1, GL_FALSE, glm::value_ptr(mainModel));
    if (localLightsettings->lightgame)
      glUniformMatrix4fv(uni_MVP, 1, GL_FALSE, glm::value_ptr(light_main_MVP));
    else
      glUniformMatrix4fv(uni_MVP, 1, GL_FALSE, glm::value_ptr(main_MVP));
    bool sliceActive = (!localLightsettings->lightgame && localSliceSettings &&
                        localSliceSettings->enabled);
    bool wireframeActive = (sliceActive && localSliceSettings->wireframe);

    if (wireframeActive) {
      glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
    }

    glBindVertexArray(VAO);
    glDrawElements(GL_TRIANGLES, vertexCount, GL_UNSIGNED_INT, 0);

    if (settings.wireframeOverlay) {
      glUniform1i(glGetUniformLocation(lightshaderProgram, "wire"), 1);
      GLint mode[2];
      GLboolean writeDepth;
      GLfloat factor, units;
      const bool offset = glIsEnabled(GL_POLYGON_OFFSET_LINE);
      glGetIntegerv(GL_POLYGON_MODE, mode);
      glGetBooleanv(GL_DEPTH_WRITEMASK, &writeDepth);
      glGetFloatv(GL_POLYGON_OFFSET_FACTOR, &factor);
      glGetFloatv(GL_POLYGON_OFFSET_UNITS, &units);
      glEnable(GL_POLYGON_OFFSET_LINE);
      glPolygonOffset(-1, -1);
      glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
      glDepthMask(GL_FALSE);
      glDrawElements(GL_TRIANGLES, vertexCount, GL_UNSIGNED_INT, 0);
      glDepthMask(writeDepth);
      glPolygonMode(GL_FRONT_AND_BACK, mode[0]);
      if (!offset) glDisable(GL_POLYGON_OFFSET_LINE);
      glPolygonOffset(factor, units);
      glUniform1i(glGetUniformLocation(lightshaderProgram, "wire"), 0);
    }
    for (int i = 0; i < 3; i++) glBindSampler(i, 0);
  }
  if (!localLightsettings->lightgame) {
    glUseProgram(basicshaderProgram);
    // рисуем оси:
    // отправляем нужные матрицы
    glUniformMatrix4fv(glGetUniformLocation(basicshaderProgram, "MVP"), 1,
                       GL_FALSE, glm::value_ptr(axes_MVP));
    int basic_Ambient =
        glGetUniformLocation(basicshaderProgram, "AmbientLight");
    glUniform1f(basic_Ambient, 1.0f);

    // 1. Рисуем 3D-сечение в основном вьюпорте, ДО смены glViewport в
    // RenderAxes()
    if (sliceActive && slice3DVertexCount > 0) {
      glDisable(GL_DEPTH_TEST);

      glUniformMatrix4fv(glGetUniformLocation(basicshaderProgram, "MVP"), 1,
                         GL_FALSE, glm::value_ptr(main_MVP));
      glBindVertexArray(slice3D_VAO);
      glLineWidth(2.5f);
      glDrawArrays(GL_LINES, 0, slice3DVertexCount);

      glEnable(GL_DEPTH_TEST);
    }

    // 2. Мировая сетка и угловой гизмо (переключает glViewport на 120x120)
    RenderAxes();
    RenderProjection();
  } else {
    // Включаем базовый шейдер для отрисовки самих светильников
    glUseProgram(basicshaderProgram);
    int basic_MVP = glGetUniformLocation(basicshaderProgram, "MVP");

    // Ставим максимальную яркость, чтобы светильники всегда были ярко-белыми
    int basic_Ambient =
        glGetUniformLocation(basicshaderProgram, "AmbientLight");
    glUniform1f(basic_Ambient, 1.0f);

    // Рисуем маленькую лампочку, если включена
    if (localLightsettings->lamp) {
      glUniformMatrix4fv(basic_MVP, 1, GL_FALSE,
                         glm::value_ptr(lightSourse_MVP));
      RenderLightSource();
    }

    // Рисуем далёкое огромное солнце, если включено
    if (localLightsettings->sunLight) {
      glUniformMatrix4fv(basic_MVP, 1, GL_FALSE, glm::value_ptr(sunSourse_MVP));
      RenderLightSource();
    }
  }
}

void Renderer::SetSize(int framebuffer_width, int framebuffer_height,
                       int menuSize) {
  bool resized = screenWidth != framebuffer_width ||
                 screenHeight != framebuffer_height || menuWinWidth != menuSize;
  screenWidth = framebuffer_width;
  screenHeight = framebuffer_height;
  if (menuWinWidth == menuSize) changes = true;
  menuWinWidth = menuSize;

  projWinWidth = framebuffer_width / 5;
  return changes;
}
void Renderer::SetLightData(LightSettings* light) {
  localLightsettings = light;
  light->depthPreview = previewTexture;
};
void Renderer::SetVideoData() {
  // этот массив позже станет изменяемым по нажатию кнопки "start"
  float vertices[] = {// positions         // colors
                      -0.5f, -0.5f, -0.5f, 1.0f, 1.0f,  0.0f, -0.5f, -0.5f,
                      0.5f,  1.0f,  0.0f,  0.0f, -0.5f, 0.5f, -0.5f, 0.0f,
                      0.0f,  1.0f,  -0.5f, 0.5f, 0.5f,  0.0f, 1.0f,  0.0f,
                      0.5f,  -0.5f, -0.5f, 0.0f, 1.0f,  0.0f, 0.5f,  -0.5f,
                      0.5f,  0.0f,  0.0f,  1.0f, 0.5f,  0.5f, -0.5f, 1.0f,
                      0.0f,  0.0f,  0.5f,  0.5f, 0.5f,  1.0f, 1.0f,  0.0f};

  unsigned int indices[] = {0, 1, 4, 1, 5, 4, 2, 7, 3, 2, 6, 7,
                            0, 6, 2, 0, 4, 6, 1, 3, 7, 1, 5, 7,
                            0, 2, 3, 0, 3, 1, 4, 7, 6, 4, 5, 7};

  std::vector<float> cube;
  std::vector<unsigned> faces;
  for (int i = 0; i < 36; i += 3) {
    auto pos = [&](int k) {
      return glm::make_vec3(vertices + indices[i + k] * 6);
    };
    auto n = glm::normalize(glm::cross(pos(1) - pos(0), pos(2) - pos(0)));
    bool reverse = glm::dot(n, pos(0)) < 0;
    if (reverse) n = -n;
    for (int j = 0; j < 3; j++) {
      auto p = vertices + indices[i + (reverse ? 2 - j : j)] * 6;
      faces.push_back(faces.size());
      cube.insert(cube.end(), p, p + 6);
      cube.insert(cube.end(), {n.x, n.y, n.z});
    }
  }
  UpdateMesh(cube, faces);
}

unsigned int Renderer::BuildShader(const char* vertexPath,
                                   const char* fragmentPath) {
  const auto directory = executable_directory();
  const auto vertexCode = read_shader(directory / vertexPath);
  const auto fragmentCode = read_shader(directory / fragmentPath);
  const char* vShaderCode = vertexCode.c_str();
  const char* fShaderCode = fragmentCode.c_str();

  // create vertex shader
  unsigned int vertexShader = glCreateShader(GL_VERTEX_SHADER);
  int success;
  char infoLog[512];
  glShaderSource(vertexShader, 1, &vShaderCode, NULL);
  glCompileShader(vertexShader);
  // print compile errors if any
  glGetShaderiv(vertexShader, GL_COMPILE_STATUS, &success);
  if (!success) {
    glGetShaderInfoLog(vertexShader, 512, NULL, infoLog);
    std::cout << "ERROR::SHADER::VERTEX::COMPILATION_FAILED\n"
              << infoLog << std::endl;
  };

  // create fragment shader
  unsigned int fragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
  glShaderSource(fragmentShader, 1, &fShaderCode, NULL);
  glCompileShader(fragmentShader);
  // print compile errors if any
  glGetShaderiv(fragmentShader, GL_COMPILE_STATUS, &success);
  if (!success) {
    glGetShaderInfoLog(fragmentShader, 512, NULL, infoLog);
    std::cout << "ERROR::SHADER::FRAGMENT::COMPILATION_FAILED\n"
              << infoLog << std::endl;
  };

  // shader program
  unsigned int shaderProgram = glCreateProgram();
  glAttachShader(shaderProgram, vertexShader);
  glAttachShader(shaderProgram, fragmentShader);
  glLinkProgram(shaderProgram);
  // print linking errors if any
  glGetProgramiv(shaderProgram, GL_LINK_STATUS, &success);
  if (!success) {
    glGetProgramInfoLog(shaderProgram, 512, NULL, infoLog);
    std::cout << "ERROR::SHADER::PROGRAM::LINKING_FAILED\n"
              << infoLog << std::endl;
  }
  // delete shaders; they’re linked into our program and no longer necessary
  glDeleteShader(vertexShader);
  glDeleteShader(fragmentShader);
  if (!success) {
    glDeleteProgram(shaderProgram);
    throw std::runtime_error(std::string(fragmentPath) + " " + infoLog);
  }
  glUseProgram(shaderProgram);
  return shaderProgram;
}

void Renderer::BuildViewMatrixs() {
  int spaceForProj = (!localLightsettings->lightgame ? 1 : 0);
  int screemWindth_tmp = std::max(1, screenWidth - spaceForProj * projWinWidth -
                                         spaceForProj * menuWinWidth);
  glm::mat4 mainProj = glm::perspective(
      glm::radians(60.0f),
      (float)(screemWindth_tmp) / std::max(1, screenHeight), 0.1f, 100.0f);
  activeCamera =
      localLightsettings->lightgame ? cameraPos : glm::vec3(0, 0, distance);
  activeFront =
      localLightsettings->lightgame ? cameraFront : glm::vec3(0, 0, -1);
  mainModel = rotMatrix;
  const auto mainView =
      glm::lookAt(activeCamera, activeCamera + activeFront, cameraUp);
  main_MVP = mainProj * mainView * mainModel;
  if (!localLightsettings->lightgame) {
    //-----------------AXES MATRIX------------------
    glm::mat4 axesView =
        glm::lookAt(glm::vec3(0.0f, 0.0f, 3.0f), glm::vec3(0.0f, 0.0f, -1.0f),
                    glm::vec3(0.0f, 1.0f, 0.0f));
    glm::mat4 axesProj = glm::ortho(-1.5f, 1.5f, -1.5f, 1.5f, 0.1f, 10.0f);
    axes_MVP = axesProj * axesView * rotMatrix;
  }
  // 0. Матрица теней СОЛНЦА (лучи параллельны -> ортографическая проекция)
  if (localLightsettings->needs_light(DebugLight::Sun)) {
    float yawRad = glm::radians(localLightsettings->sun_yaw);
    float pitchRad = glm::radians(localLightsettings->sun_pitch);
    glm::vec3 sunDir =
        glm::normalize(glm::vec3(cos(pitchRad) * cos(yawRad), sin(pitchRad),
                                 cos(pitchRad) * sin(yawRad)));

    // --- ВИЗУАЛЬНОЕ СОЛНЦЕ ---
    // Ставим куб в 50 юнитах от камеры в сторону источника
    glm::vec3 visualSunPos = activeCamera + sunDir * 50.0f;
    glm::mat4 sModel = glm::translate(glm::mat4(1.0f), visualSunPos);
    sModel = glm::scale(sModel, glm::vec3(5.0f));  // Делаем куб в 5 раз больше
    sunSourse_MVP = mainProj * mainView * sModel;
    // -------------------------

    float shadowExtent = std::max(5.0f, objectRadius * 1.5f);
    glm::mat4 lightProj = glm::ortho(-shadowExtent, shadowExtent, -shadowExtent,
                                     shadowExtent, 0.1f, shadowExtent * 5.0f);
    glm::mat4 lightView =
        glm::lookAt(sunDir * (shadowExtent * 1.5f), glm::vec3(0.0f),
                    glm::vec3(0.0f, 1.0f, 0.0f));
    lightSpaceMatrix[0] = lightProj * lightView;
  }

  // 1. Матрица кубика и теней ЛАМПОЧКИ (перспективная проекция на центр
  // сцены)
  if (localLightsettings->needs_light(DebugLight::Lamp)) {
    glm::vec3 pos = localLightsettings->point_light_pos;
    glm::mat4 cubeModel = glm::translate(glm::mat4(1.0f), pos);
    lightSourse_MVP = mainProj * mainView * cubeModel;

    pointShadowFarPlane = std::max(25.0f, objectRadius * 4.0f);
    glm::mat4 shadowProj =
        glm::perspective(glm::radians(90.0f), 1.0f, 0.05f, pointShadowFarPlane);

    pointShadowMatrices[0] =
        shadowProj * glm::lookAt(pos, pos + glm::vec3(1.0f, 0.0f, 0.0f),
                                 glm::vec3(0.0f, -1.0f, 0.0f));
    pointShadowMatrices[1] =
        shadowProj * glm::lookAt(pos, pos + glm::vec3(-1.0f, 0.0f, 0.0f),
                                 glm::vec3(0.0f, -1.0f, 0.0f));
    pointShadowMatrices[2] =
        shadowProj * glm::lookAt(pos, pos + glm::vec3(0.0f, 1.0f, 0.0f),
                                 glm::vec3(0.0f, 0.0f, 1.0f));
    pointShadowMatrices[3] =
        shadowProj * glm::lookAt(pos, pos + glm::vec3(0.0f, -1.0f, 0.0f),
                                 glm::vec3(0.0f, 0.0f, -1.0f));
    pointShadowMatrices[4] =
        shadowProj * glm::lookAt(pos, pos + glm::vec3(0.0f, 0.0f, 1.0f),
                                 glm::vec3(0.0f, -1.0f, 0.0f));
    pointShadowMatrices[5] =
        shadowProj * glm::lookAt(pos, pos + glm::vec3(0.0f, 0.0f, -1.0f),
                                 glm::vec3(0.0f, -1.0f, 0.0f));
  }

  // 2. Матрица теней ПРОЖЕКТОРА (совпадает с позицией и взглядом камеры)
  if (localLightsettings->needs_light(DebugLight::Spotlight)) {
    float fov =
        glm::clamp(localLightsettings->spot_outer_cutoff * 2.0f, 10.0f, 120.0f);
    glm::mat4 lightProj =
        glm::perspective(glm::radians(fov), 1.0f, 0.3f, 25.0f);
    glm::mat4 lightView =
        glm::lookAt(activeCamera, activeCamera + activeFront, cameraUp);
    lightSpaceMatrix[2] = lightProj * lightView;
  }
}

void Renderer::RotateObject(float deltaX, float deltaY) {
  const float sensitivity = 0.005f;
  glm::mat4 delta_rot = glm::mat4(1.0f);
  delta_rot =
      glm::rotate(delta_rot, deltaX * sensitivity, glm::vec3(0.0f, 1.0f, 0.0f));
  delta_rot =
      glm::rotate(delta_rot, deltaY * sensitivity, glm::vec3(1.0f, 0.0f, 0.0f));
  rotMatrix = delta_rot * rotMatrix;
}

void Renderer::MoveCamera(float forward, float right, float up, float dt) {
  const float speed = 2.5f * dt;
  // Вектор "вправо" перпендикулярен взгляду и мировому верху
  glm::vec3 rightVec = glm::normalize(glm::cross(cameraFront, cameraUp));

  cameraPos += cameraFront * (forward * speed);
  cameraPos += rightVec * (right * speed);
  cameraPos += cameraUp * (up * speed);
}

void Renderer::RotateCamera(float deltaX, float deltaY) {
  const float sensitivity = 0.15f;
  yaw += deltaX * sensitivity;
  pitch -= deltaY * sensitivity;  // Инвертируем Y для привычного обзора

  if (pitch > 89.0f) pitch = 89.0f;
  if (pitch < -89.0f) pitch = -89.0f;

  glm::vec3 front;
  front.x = cos(glm::radians(yaw)) * cos(glm::radians(pitch));
  front.y = sin(glm::radians(pitch));
  front.z = sin(glm::radians(yaw)) * cos(glm::radians(pitch));
  cameraFront = glm::normalize(front);
}

void Renderer::SetDefoultPos() {
  rotMatrix = glm::mat4(1.0f);

  rotMatrix =
      glm::rotate(rotMatrix, glm::radians(30.0f), glm::vec3(1.0f, 0.0f, 0.0f));
  rotMatrix =
      glm::rotate(rotMatrix, glm::radians(-45.0f), glm::vec3(0.0f, 1.0f, 0.0f));

  distance = defaultDistance;
}

void Renderer::FitCameraToBounds(const MeshBounds& bounds) {
  float safeRadius = std::max(bounds.radius, 0.5f);

  float aspect =
      (screenHeight > 0)
          ? static_cast<float>(screenWidth - projWinWidth - menuWinWidth) /
                static_cast<float>(screenHeight)
          : 1.0f;
  float halfFovV = glm::radians(fovDegrees) * 0.5f;
  float halfFovH = std::atan(std::tan(halfFovV) * aspect);
  float minHalfFov = std::min(halfFovV, halfFovH);

  const float margin = 1.35f;
  float fitDist = (safeRadius / std::sin(minHalfFov)) * margin;

  objectCenter = bounds.center;
  objectRadius = safeRadius;
  defaultDistance = fitDist;
  distance = fitDist;
  minDistance = safeRadius * 1.15f;

  zNear = std::max(0.05f, safeRadius * 0.02f);
  zFar = std::max(100.0f, fitDist + safeRadius * 4.0f);
  zoomStep = safeRadius * 0.15f;
  UpdateProjFrames(bounds);
  RebuildWorldGrid(bounds);
}

void Renderer::ZoomObject(float delta_z) {
  distance += zoomStep * delta_z;
  if (distance < minDistance) distance = minDistance;
}

void Renderer::UpdateProjFrames(const MeshBounds& bounds) {
  auto makeFrame = [](float uMin, float uMax, float vMin, float vMax,
                      bool keepAspect) {
    float uCenter = (uMin + uMax) * 0.5f;
    float vCenter = (vMin + vMax) * 0.5f;

    // Защита от плоских/вырожденных проекций + отступ 20% от краёв слота
    float halfU = std::max((uMax - uMin) * 0.5f, 0.5f) * 1.2f;
    float halfV = std::max((vMax - vMin) * 0.5f, 0.5f) * 1.2f;

    if (keepAspect) {
      float half = std::max(halfU, halfV);
      halfU = half;
      halfV = half;
    }

    float left = uCenter - halfU;
    float right = uCenter + halfU;
    float bottom = vCenter - halfV;
    float top = vCenter + halfV;

    Proj2DFrame frame;
    frame.ortho = glm::ortho(left, right, bottom, top, -1.0f, 1.0f);

    // Где в координатах [-1, 1] оказывается математический ноль (0, 0)
    float rawNdcX = -(left + right) / (right - left);
    float rawNdcY = -(bottom + top) / (top - bottom);

    // Если ноль за пределами кадра — прижимаем ось к краю слота
    frame.axisNdcX = std::clamp(rawNdcX, -0.85f, 0.85f);
    frame.axisNdcY = std::clamp(rawNdcY, -0.85f, 0.85f);
    return frame;
  };

  // i = 2 (верхний):  плоскость XY — держим масштаб 1:1, чтобы круг не стал
  // овалом
  projFrames[2] = makeFrame(bounds.mathMin.x, bounds.mathMax.x,
                            bounds.mathMin.y, bounds.mathMax.y, true);
  // i = 1 (средний):  плоскость XZ — независимый масштаб по Z
  projFrames[1] = makeFrame(bounds.mathMin.x, bounds.mathMax.x,
                            bounds.mathMin.z, bounds.mathMax.z, false);
  // i = 0 (нижний):   плоскость YZ — независимый масштаб по Z
  projFrames[0] = makeFrame(bounds.mathMin.y, bounds.mathMax.y,
                            bounds.mathMin.z, bounds.mathMax.z, false);
}

void Renderer::RenderProjection() const {
  // 10 пикселей отступ между квадратами
  int padding = 10;
  int slotHeight = screenHeight / 3;
  int projSlotSize =
      std::max(std::min(projWinWidth, slotHeight) - 2 * padding, 1);
  // центрируем оси проекций
  int paddingCentering = (projWinWidth - projSlotSize) / 2;
  int paddingBotton = 5;
  int basic_MVP = glGetUniformLocation(basicshaderProgram, "MVP");

  glDisable(GL_DEPTH_TEST);
  glEnable(GL_SCISSOR_TEST);

  // общий фон панели проекций
  glScissor(screenWidth - projWinWidth, 0, projWinWidth, screenHeight);
  float intensity = 0.6;
  glClearColor(intensity * 42.0f / 255.0, intensity * 42.0f / 255.0,
               intensity * 53.0f / 255, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT);

  for (int i = 0; i < 3; i++) {
    int slotStartX = screenWidth - projWinWidth + paddingCentering;
    int slotStartY = i * slotHeight + paddingBotton;
    glScissor(slotStartX, slotStartY, projSlotSize, projSlotSize);
    glViewport(slotStartX, slotStartY, projSlotSize, projSlotSize);

    intensity = 0.2;
    glClearColor(intensity * 42.0f / 255.0, intensity * 42.0f / 255.0,
                 intensity * 53.0f / 255, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    // =========== ОСИ ==============
    glBindVertexArray(projAxes_VAO);
    glLineWidth(1.5f);

    // Горизонтальная ось (вершины 0..9), сдвинутая по вертикали в axisNdcY
    glm::mat4 hAxisMat =
        glm::translate(glm::mat4(1.0f),
                       glm::vec3(0.0f, projFrames[i].axisNdcY, 0.0f)) *
        glm::scale(glm::mat4(1.0f), glm::vec3(0.9f, 0.9f, 1.0f));
    glUniformMatrix4fv(basic_MVP, 1, GL_FALSE, glm::value_ptr(hAxisMat));
    if (projFrames[i].axisNdcX > 0.80f) {
      glDrawArrays(GL_LINES, 0, 2);
      glDrawArrays(GL_LINES, 6, 4);
    } else {
      glDrawArrays(GL_LINES, 0, 6);
    }
    // Вертикальная ось (вершины 10..19), сдвинутая по горизонтали в axisNdcX
    glm::mat4 vAxisMat =
        glm::translate(glm::mat4(1.0f),
                       glm::vec3(projFrames[i].axisNdcX, 0.0f, 0.0f)) *
        glm::scale(glm::mat4(1.0f), glm::vec3(0.9f, 0.9f, 1.0f));
    glUniformMatrix4fv(basic_MVP, 1, GL_FALSE, glm::value_ptr(vAxisMat));
    if (projFrames[i].axisNdcY > 0.80f) {
      glDrawArrays(GL_LINES, 10, 2);
      glDrawArrays(GL_LINES, 16, 4);
    } else {
      glDrawArrays(GL_LINES, 10, 6);
    }

    // ============== Проекции ====================
    // Так как мы идём по окна снизу вверх, то проекция XY имеет i = 2
    if (i == 2 && projXYVertexCount > 0) {
      glUniformMatrix4fv(basic_MVP, 1, GL_FALSE,
                         glm::value_ptr(projFrames[2].ortho));
      glBindVertexArray(projXY_VAO);
      glLineWidth(2.0f);
      glDrawArrays(GL_LINES, 0, projXYVertexCount);
    } else if (i == 1 && projXZVertexCount > 0) {
      glUniformMatrix4fv(basic_MVP, 1, GL_FALSE,
                         glm::value_ptr(projFrames[1].ortho));
      glBindVertexArray(projXZ_VAO);
      glLineWidth(2.0f);
      glDrawArrays(GL_LINES, 0, projXZVertexCount);
    } else if (i == 0 && projYZVertexCount > 0) {
      glUniformMatrix4fv(basic_MVP, 1, GL_FALSE,
                         glm::value_ptr(projFrames[0].ortho));
      glBindVertexArray(projYZ_VAO);
      glLineWidth(2.0f);
      glDrawArrays(GL_LINES, 0, projYZVertexCount);
    }
    if (localSliceSettings && localSliceSettings->enabled &&
        sliceProjVertexCount[i] > 0) {
      glUniformMatrix4fv(basic_MVP, 1, GL_FALSE,
                         glm::value_ptr(projFrames[i].ortho));
      glBindVertexArray(sliceProj_VAO[i]);
      glLineWidth(2.0f);
      glDrawArrays(GL_LINES, 0, sliceProjVertexCount[i]);
    }
  }
  glDisable(GL_SCISSOR_TEST);
  glEnable(GL_DEPTH_TEST);
}

void Renderer::RenderAxes() const {
  // размер квадрата под оси
  const int axesSize = 120;
  // отступ слева
  const int paddingleft = 15;

  glViewport(screenWidth - axesSize - paddingleft - projWinWidth,
             screenHeight - axesSize - paddingleft, axesSize, axesSize);

  glClear(GL_DEPTH_BUFFER_BIT);

  glBindVertexArray(axes_VAO);
  glLineWidth(3.0);
  glDrawArrays(GL_LINES, 0, 28);
}
void Renderer::RenderLightSource() const {
  glBindVertexArray(lightSourse_VAO);
  glDrawArrays(GL_TRIANGLES, 0, 36);
}

void Renderer::RenderLightGame() const {
  const auto& l = *localLightsettings;
  auto location = [&](const char* name) {
    return glGetUniformLocation(lightshaderProgram, name);
  };
  glUniform1i(location("debugView"), static_cast<int>(l.debugView));
  glUniform1i(location("debugLight"), static_cast<int>(l.debugLight));
  glUniform1i(location("disableShadows"), l.disableShadows);
  glUniform1f(location("sunWidth"), 2 * std::max(5.f, 1.5f * objectRadius));
  glUniform1f(
      location("spotWidth"),
      2 * std::tan(glm::radians(glm::clamp(l.spot_outer_cutoff, 5.f, 60.f))));
  for (int i = 0; i < 3; i++) {
    const auto& cfg = l.shadows[i];
    const auto prefix = "settings[" + std::to_string(i) + "].";
    glUniform3f(location((prefix + "biasRadius").c_str()), cfg.depthBias,
                cfg.normalBias, cfg.filterRadius);
    glUniform1i(location((prefix + "rpdb").c_str()), cfg.useRPDB);
    glUniform1i(location((prefix + "poisson").c_str()),
                cfg.filter == ShadowFilter::PoissonDisk);
    glBindSampler(i, i == 1 ? 0 : shadowSamplers[cfg.useRPDB ? 0 : 1]);
  }
  glActiveTexture(GL_TEXTURE0);

  int uni_AmbientLight =
      glGetUniformLocation(lightshaderProgram, "AmbientLight");
  glUniform1f(uni_AmbientLight, localLightsettings->back_intensity);

  glUniform1i(glGetUniformLocation(lightshaderProgram, "useSun"),
              localLightsettings->sunLight ? 1 : 0);
  glUniform1i(glGetUniformLocation(lightshaderProgram, "useLamp"),
              localLightsettings->lamp ? 1 : 0);
  glUniform1i(glGetUniformLocation(lightshaderProgram, "useSpotlight"),
              localLightsettings->spotlight ? 1 : 0);

  glUniform3fv(glGetUniformLocation(lightshaderProgram, "viewPos"), 1,
               glm::value_ptr(activeCamera));
  glUniform1f(glGetUniformLocation(lightshaderProgram, "diffuseStrength"),
              localLightsettings->diffuse_intensity);
  glUniform1f(glGetUniformLocation(lightshaderProgram, "specularStrength"),
              localLightsettings->specular_intensity);
  glUniform1f(glGetUniformLocation(lightshaderProgram, "shininess"),
              localLightsettings->shininess);

  // Слот 0: Солнце (2D)
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, depthMap[0]);
  glUniform1i(glGetUniformLocation(lightshaderProgram, "shadowMapSun"), 0);
  glUniformMatrix4fv(
      glGetUniformLocation(lightshaderProgram, "dirLight.lightSpaceMatrix"), 1,
      GL_FALSE, glm::value_ptr(lightSpaceMatrix[0]));

  // Слот 1: Лампа (Cubemap)
  glActiveTexture(GL_TEXTURE1);
  glBindTexture(GL_TEXTURE_CUBE_MAP, depthCubemap);
  glUniform1i(glGetUniformLocation(lightshaderProgram, "shadowMapLamp"), 1);
  glUniform1f(glGetUniformLocation(lightshaderProgram, "pointShadowFarPlane"),
              pointShadowFarPlane);

  // Слот 2: Прожектор (2D)
  glActiveTexture(GL_TEXTURE2);
  glBindTexture(GL_TEXTURE_2D, depthMap[2]);
  glUniform1i(glGetUniformLocation(lightshaderProgram, "shadowMapSpot"), 2);
  glUniformMatrix4fv(
      glGetUniformLocation(lightshaderProgram, "spotLight.lightSpaceMatrix"), 1,
      GL_FALSE, glm::value_ptr(lightSpaceMatrix[2]));
  glActiveTexture(GL_TEXTURE0);

  // --- ДАННЫЕ ДЛЯ СОЛНЦА ---
  if (localLightsettings->needs_light(DebugLight::Sun)) {
    float yawRad = glm::radians(localLightsettings->sun_yaw);
    float pitchRad = glm::radians(localLightsettings->sun_pitch);
    glm::vec3 sunDir(cos(pitchRad) * cos(yawRad), sin(pitchRad),
                     cos(pitchRad) * sin(yawRad));

    glUniform3fv(glGetUniformLocation(lightshaderProgram, "dirLight.direction"),
                 1, glm::value_ptr(sunDir));
    glUniform3fv(glGetUniformLocation(lightshaderProgram, "dirLight.color"), 1,
                 glm::value_ptr(localLightsettings->sun_color));
  }

  // --- ДАННЫЕ ДЛЯ ЛАМПОЧКИ (КУБИКА) ---
  if (localLightsettings->needs_light(DebugLight::Lamp)) {
    glUniform3fv(
        glGetUniformLocation(lightshaderProgram, "pointLight.position"), 1,
        glm::value_ptr(localLightsettings->point_light_pos));
    glUniform3fv(glGetUniformLocation(lightshaderProgram, "pointLight.color"),
                 1, glm::value_ptr(localLightsettings->lamp_color));
  }

  // --- ДАННЫЕ ДЛЯ ПРОЖЕКТОРА (ФОНАРИКА) ---
  if (localLightsettings->needs_light(DebugLight::Spotlight)) {
    glUniform3fv(glGetUniformLocation(lightshaderProgram, "spotLight.position"),
                 1, glm::value_ptr(activeCamera));
    glUniform3fv(
        glGetUniformLocation(lightshaderProgram, "spotLight.direction"), 1,
        glm::value_ptr(activeFront));
    glUniform3fv(glGetUniformLocation(lightshaderProgram, "spotLight.color"), 1,
                 glm::value_ptr(localLightsettings->spot_color));

    // Передаём косинусы углов (в шейдере сравнение идёт через скалярное
    // произведение dot)
    glUniform1f(glGetUniformLocation(lightshaderProgram, "spotLight.cutOff"),
                glm::cos(glm::radians(localLightsettings->spot_cutoff)));
    glUniform1f(
        glGetUniformLocation(lightshaderProgram, "spotLight.outerCutOff"),
        glm::cos(glm::radians(localLightsettings->spot_outer_cutoff)));
  }
}

void Renderer::render_depth_preview() const {
  const int i = static_cast<int>(localLightsettings->debugLight);
  glBindFramebuffer(GL_FRAMEBUFFER, previewFramebuffer);
  glViewport(0, 0, 512, 512);
  glUseProgram(previewProgram);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, depthMap[i == 2 ? 2 : 0]);
  glBindSampler(0, shadowSamplers[2]);
  glActiveTexture(GL_TEXTURE1);
  glBindTexture(GL_TEXTURE_CUBE_MAP, depthCubemap);
  glUniform1i(glGetUniformLocation(previewProgram, "cubeMap"), 1);
  glUniform1i(glGetUniformLocation(previewProgram, "source"), i);
  glUniform1i(glGetUniformLocation(previewProgram, "face"),
              localLightsettings->cubeFace);
  glUniform2f(glGetUniformLocation(previewProgram, "clipRange"), .3f, 25.f);
  glBindVertexArray(VAO);
  glDrawArrays(GL_TRIANGLES, 0, 3);
  glBindSampler(0, 0);
  glActiveTexture(GL_TEXTURE0);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

static void check_framebuffer() {
  if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
    throw std::runtime_error("Incomplete shadow framebuffer");
}

void Renderer::InitShadowMap() {
  previewProgram =
      BuildShader("shaders/depth_preview.vert", "shaders/depth_preview.frag");
  glGenFramebuffers(1, &previewFramebuffer);
  glBindFramebuffer(GL_FRAMEBUFFER, previewFramebuffer);
  glGenTextures(1, &previewTexture);
  glBindTexture(GL_TEXTURE_2D, previewTexture);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 512, 512, 0, GL_RGBA,
               GL_UNSIGNED_BYTE, nullptr);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                         previewTexture, 0);
  check_framebuffer();
  glGenFramebuffers(3, depthMapFBO);
  glGenTextures(3, depthMap);

  float borderColor[] = {1.0f, 1.0f, 1.0f, 1.0f};

  for (int i = 0; i < 3; ++i) {
    if (i == 1) continue;
    glBindTexture(GL_TEXTURE_2D, depthMap[i]);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, SHADOW_WIDTH,
                 SHADOW_HEIGHT, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor);

    glBindFramebuffer(GL_FRAMEBUFFER, depthMapFBO[i]);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D,
                           depthMap[i], 0);
    // Цветовой буфер не нужен, пишем только глубину
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    check_framebuffer();
  }
  glGenSamplers(3, shadowSamplers);
  for (int i = 0; i < 3; i++) {
    GLuint id = shadowSamplers[i];
    glSamplerParameteri(id, GL_TEXTURE_COMPARE_MODE,
                        i == 2 ? GL_NONE : GL_COMPARE_REF_TO_TEXTURE);
    glSamplerParameteri(id, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    glSamplerParameteri(id, GL_TEXTURE_MIN_FILTER,
                        i == 1 ? GL_LINEAR : GL_NEAREST);
    glSamplerParameteri(id, GL_TEXTURE_MAG_FILTER,
                        i == 1 ? GL_LINEAR : GL_NEAREST);
    glSamplerParameteri(id, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glSamplerParameteri(id, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    glSamplerParameterfv(id, GL_TEXTURE_BORDER_COLOR, borderColor);
  }
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
}
void Renderer::InitPointShadowMap() {
  glGenFramebuffers(1, &pointDepthFBO);
  glGenTextures(1, &depthCubemap);

  glBindTexture(GL_TEXTURE_CUBE_MAP, depthCubemap);
  for (unsigned int i = 0; i < 6; ++i) {
    glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 0, GL_DEPTH_COMPONENT24,
                 POINT_SHADOW_SIZE, POINT_SHADOW_SIZE, 0, GL_DEPTH_COMPONENT,
                 GL_FLOAT, nullptr);
  }
  glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);

  glBindFramebuffer(GL_FRAMEBUFFER, pointDepthFBO);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
                         GL_TEXTURE_CUBE_MAP_POSITIVE_X, depthCubemap, 0);
  glDrawBuffer(GL_NONE);
  glReadBuffer(GL_NONE);
  check_framebuffer();
  glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Renderer::RenderShadowPass() const {
  glEnable(GL_POLYGON_OFFSET_FILL);
  glPolygonOffset(localLightsettings->polygonOffsetFactor,
                  localLightsettings->polygonOffsetUnits);

  glBindVertexArray(VAO);
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);

  // 1. Солнце (0) и Прожектор (2) — 2D-карты теней
  glUseProgram(shadowShaderProgram);
  glUniformMatrix4fv(glGetUniformLocation(shadowShaderProgram, "model"), 1,
                     GL_FALSE, glm::value_ptr(mainModel));
  glViewport(0, 0, SHADOW_WIDTH, SHADOW_HEIGHT);
  int uni_lightSpace =
      glGetUniformLocation(shadowShaderProgram, "lightSpaceMatrix");

  int map2DIndices[2] = {0, 2};
  bool active2D[2] = {localLightsettings->needs_light(DebugLight::Sun),
                      localLightsettings->needs_light(DebugLight::Spotlight)};
  for (int k = 0; k < 2; ++k) {
    if (!active2D[k]) continue;
    int idx = map2DIndices[k];
    glBindFramebuffer(GL_FRAMEBUFFER, depthMapFBO[idx]);
    glClear(GL_DEPTH_BUFFER_BIT);
    glUniformMatrix4fv(uni_lightSpace, 1, GL_FALSE,
                       glm::value_ptr(lightSpaceMatrix[idx]));
    glDrawElements(GL_TRIANGLES, vertexCount, GL_UNSIGNED_INT, 0);
  }

  glDisable(GL_POLYGON_OFFSET_FILL);
  glPolygonOffset(0, 0);
  // 2. Лампочка — 6 граней кубической карты
  if (localLightsettings->needs_light(DebugLight::Lamp)) {
    glUseProgram(pointShadowShaderProgram);
    glViewport(0, 0, POINT_SHADOW_SIZE, POINT_SHADOW_SIZE);
    glBindFramebuffer(GL_FRAMEBUFFER, pointDepthFBO);

    glUniformMatrix4fv(glGetUniformLocation(pointShadowShaderProgram, "model"),
                       1, GL_FALSE, glm::value_ptr(mainModel));
    glUniform3fv(glGetUniformLocation(pointShadowShaderProgram, "lightPos"), 1,
                 glm::value_ptr(localLightsettings->point_light_pos));
    glUniform1f(glGetUniformLocation(pointShadowShaderProgram, "farPlane"),
                pointShadowFarPlane);

    int uni_shadowMat =
        glGetUniformLocation(pointShadowShaderProgram, "shadowMatrix");
    for (unsigned int face = 0; face < 6; ++face) {
      glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
                             GL_TEXTURE_CUBE_MAP_POSITIVE_X + face,
                             depthCubemap, 0);
      glClear(GL_DEPTH_BUFFER_BIT);
      glUniformMatrix4fv(uni_shadowMat, 1, GL_FALSE,
                         glm::value_ptr(pointShadowMatrices[face]));
      glDrawElements(GL_TRIANGLES, vertexCount, GL_UNSIGNED_INT, 0);
    }
  }

  glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Renderer::UpdateMesh(std::span<const float> vertices,
                          std::span<const unsigned int> indices) {
  rays->update(vertices, indices);
  if (vertices.empty() || indices.empty()) {
    vertexCount = 0;
    return;
  }

  glBindVertexArray(VAO);

  glBindBuffer(GL_ARRAY_BUFFER, VBO);
  glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float),
               vertices.data(), GL_DYNAMIC_DRAW);

  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
  glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int),
               indices.data(), GL_DYNAMIC_DRAW);

  glBindVertexArray(0);

  vertexCount = static_cast<GLsizei>(indices.size());
}

void Renderer::UpdateProjXY(const std::vector<float>& vertices) {
  if (vertices.empty()) {
    projXYVertexCount = 0;
    return;
  }

  glBindVertexArray(projXY_VAO);
  glBindBuffer(GL_ARRAY_BUFFER, projXY_VBO);
  glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float),
               vertices.data(), GL_DYNAMIC_DRAW);
  glBindVertexArray(0);

  projXYVertexCount = static_cast<int>(vertices.size() / 6);
}

Renderer::~Renderer() {
  glDeleteVertexArrays(1, &VAO);
  glDeleteBuffers(1, &VBO);
  glDeleteBuffers(1, &EBO);

  glDeleteVertexArrays(1, &axes_VAO);
  glDeleteBuffers(1, &axes_VBO);

  glDeleteVertexArrays(1, &lightSourse_VAO);
  glDeleteBuffers(1, &lightSourse_VBO);

  glDeleteProgram(basicshaderProgram);
  glDeleteProgram(lightshaderProgram);

  glDeleteSamplers(3, shadowSamplers);
  glDeleteProgram(previewProgram);
  glDeleteTextures(1, &previewTexture);
  glDeleteFramebuffers(1, &previewFramebuffer);
  glDeleteFramebuffers(3, depthMapFBO);
  glDeleteTextures(3, depthMap);
  glDeleteProgram(shadowShaderProgram);

  glDeleteFramebuffers(1, &pointDepthFBO);
  glDeleteTextures(1, &depthCubemap);
  glDeleteProgram(pointShadowShaderProgram);

  // 2Д проекции
  glDeleteVertexArrays(1, &projAxes_VAO);
  glDeleteBuffers(1, &projAxes_VBO);

  glDeleteVertexArrays(1, &projXY_VAO);
  glDeleteBuffers(1, &projXY_VBO);
}

}  // namespace visual_integrator
