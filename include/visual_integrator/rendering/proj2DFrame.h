#pragma once
#include <glm/gtc/matrix_transform.hpp>
#include <glm/glm.hpp>

namespace visual_integrator {

struct Proj2DFrame {
  glm::mat4 ortho = glm::ortho(-1.2f, 1.2f, -1.2f, 1.2f, -1.0f, 1.0f);
  float axisNdcX = 0.0f;
  float axisNdcY = 0.0f;
};

}  // namespace visual_integrator