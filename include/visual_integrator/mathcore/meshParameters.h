#pragma once
#include <glm/glm.hpp>

namespace visual_integrator {

struct MeshParameters {

  int CountNodes = 80;
  float x_section[2] = {-5.0f, 5.0f};
  float y_section[2] = {-5.0f, 5.0f};

};

}  // namespace visual_integrator