#pragma once
#include "visual_integrator/rendering/ray_scene.h"
#include "visual_integrator/ui/LightSettings.h"
namespace visual_integrator {
class Renderer;
class RayTracingRenderer {
 public:
  ~RayTracingRenderer();
  void update(std::span<const float> vertices, std::span<const unsigned> indices);
  void draw_grid(Renderer& r, const LightSettings& light, glm::mat4 mvp, glm::mat4 model,
                 glm::vec3 bg);
  void draw(Renderer& renderer, LightSettings& light, glm::mat4 mvp, glm::mat4 model,
            glm::vec3 camera, glm::vec3 front, glm::ivec4 viewport, glm::vec3 background);

 private:
  std::vector<float> vertices_;
  std::vector<unsigned> indices_;
  glm::vec3 low_{-.5f}, high_{.5f};
  unsigned grid_ = 0;
  void environment(unsigned program, const LightSettings& light, glm::mat4 mvp, glm::mat4 model,
                   glm::vec3 bg);
  bool dirty_ = true;
  unsigned program_ = 0, present_ = 0, vao_ = 0, fbo_ = 0, textures_[5]{}, buffers_[3]{};
  int width_ = 0, height_ = 0, count_ = 0;
  void upload();
  void resize(int width, int height);
};
}  // namespace visual_integrator
