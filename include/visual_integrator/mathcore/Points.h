#pragma once

#include <glm/vec3.hpp>

namespace visual_integrator {

struct Point2D {
  double x, y;
  Point2D() = default;
  Point2D(double var_x, double var_y) : x(var_x), y(var_y) {};
};

struct Point3D {
  double x, y, z;
  Point3D() = default;
  Point3D(double var_x, double var_y, double var_z)
      : x(var_x), y(var_y), z(var_z) {};
  glm::vec3 get() { return glm::vec3(x, y, z); }
};

}  // namespace visual_integrator