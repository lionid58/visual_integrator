#pragma once
#include <glm/glm.hpp>
#include <span>
#include <vector>
namespace visual_integrator {
struct RayTracingScene {
  // Preorder triples: lower bounds + escape address, upper bounds + first face
  // (-1 for branches), then leaf size. Escape addresses skip the entire subtree.
  std::vector<glm::vec4> nodes;
  std::vector<glm::uvec4> faces;
  std::vector<glm::vec4> attributes;
  void build(std::span<const float> vertices, std::span<const unsigned> indices);
};
}  // namespace visual_integrator
