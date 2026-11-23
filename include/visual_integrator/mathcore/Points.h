#pragma once

namespace visual_integrator {

struct Point2D {
  double x, y;
  Point2D() = default;
  Point2D(double var_x, double var_y) : x(var_x), y(var_y) {};
};

struct Point3D {
  double x, y, z;
  Point3D() = default;
  Point3D(double var_x, double var_y, double var_z) :
	  x(var_x), y(var_y), z(var_z) {};
};


}  // namespace visual_integrator