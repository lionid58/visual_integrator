#include "visual_integrator/rendering/ray_scene.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace visual_integrator {
void RayTracingScene::build(std::span<const float> v, std::span<const unsigned> ids) {
  nodes.clear();
  faces.clear();
  attributes.clear();
  if (v.size() % 9 || ids.size() % 3) throw std::invalid_argument("Invalid mesh layout");
  for (size_t i = 0; i < v.size(); i += 9) {
    attributes.emplace_back(v[i], v[i + 1], v[i + 2], 1);
    attributes.emplace_back(v[i + 6], v[i + 7], v[i + 8], 0);
  }
  auto point = [&](unsigned i) { return glm::vec3(attributes.at(2ull * i)); };
  std::vector<glm::vec3> centers;
  centers.reserve(ids.size() / 3);
  for (size_t i = 0; i < ids.size(); i += 3) {
    auto a = point(ids[i]), b = point(ids[i + 1]), c = point(ids[i + 2]);
    float area = glm::length(glm::cross(b - a, c - a));
    if (area > 0 && std::isfinite(area)) {
      faces.emplace_back(ids[i], ids[i + 1], ids[i + 2], centers.size());
      centers.push_back((a + b + c) / 3.f);
    }
  }
  if (faces.empty()) return;
  auto center = [&](glm::uvec4 f) { return centers[f.w]; };
  auto split = [&](auto&& self, int start, int end) -> void {
    glm::vec3 lo = point(faces[start].x), hi = lo, cmin = center(faces[start]), cmax = cmin;
    for (int i = start; i < end; i++) {
      auto c = center(faces[i]);
      cmin = glm::min(c, cmin);
      cmax = glm::max(c, cmax);
      for (int j = 0; j < 3; j++) {
        auto p = point(faces[i][j]);
        lo = glm::min(lo, p);
        hi = glm::max(hi, p);
      }
    }
    auto address = nodes.size();
    bool leaf = end - start <= 4;
    nodes.emplace_back(lo, 0);
    nodes.emplace_back(hi, leaf ? start : -1);
    nodes.emplace_back(leaf ? end - start : 0, 0, 0, 0);
    if (!leaf) {
      auto d = cmax - cmin;
      int axis = d.y > d.x ? 1 : 0;
      if (d.z > d[axis]) axis = 2;
      int mid = (start + end) / 2;
      std::nth_element(faces.begin() + start, faces.begin() + mid, faces.begin() + end,
                       [&](auto a, auto b) { return center(a)[axis] < center(b)[axis]; });
      self(self, start, mid);
      self(self, mid, end);
    }
    nodes[address].w = float(nodes.size());
  };
  split(split, 0, faces.size());
}
}  // namespace visual_integrator
