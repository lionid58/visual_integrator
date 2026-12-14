#pragma once
#include <vector>

namespace visual_integrator {

struct SliceSettings {
  bool enabled = false;            // Включить режим сечения
  bool wireframe = true;		   // включение каркасного режима
  int axis = 0;                    // 0 = X, 1 = Y, 2 = Z
  float range[2] = {-2.0f, 2.0f};  // Диапазон отрезка [a, b] (две секущие плоскости)
  float currentPos = 0.0f;         // Положение бегунка на отрезке [a, b]
  float fixedX = 0.0f;             // Координата X центра параллелепипеда (когда ось Y или Z)
  float fixedY = 0.0f;             // Координата Y центра параллелепипеда (когда ось X или Z)
  float boxWidth = 0.35f;          // Ширина основания параллелепипеда
  float evaluatedZ = 0.0f;         // Вычисленная высота z = f(x0, y0) для вывода в меню
};

struct SliceRenderData {
  std::vector<float> lines3D;       // 3D: две секущие плоскости + параллелепипед
  std::vector<float> projLines[3];  // 2D: [0] = YZ, [1] = XZ, [2] = XY
};

}  // namespace visual_integrator