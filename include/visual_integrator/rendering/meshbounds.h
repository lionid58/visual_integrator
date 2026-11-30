#pragma once
#include <glm/glm.hpp>

namespace visual_integrator {

struct MeshBounds {
  glm::vec3 center{0.0f};
  float radius = 1.0f;
  glm::vec3 mathMin{-1.0f, -1.0f, -1.0f};
  glm::vec3 mathMax{1.0f, 1.0f, 1.0f};
};

}  // namespace visual_integrator 