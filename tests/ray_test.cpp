#include <gtest/gtest.h>

#include "visual_integrator/rendering/ray_scene.h"
#include "visual_integrator/ui/LightSettings.h"
namespace visual_integrator {
TEST(Rays, Materials) {
  RayTracingSettings s;
  EXPECT_FALSE(s.enabled);
  EXPECT_GT(s.materials[0].reflection, s.materials[2].reflection);
  s.materials[0].reflection = .4;
  s.reset_material();
  EXPECT_FLOAT_EQ(s.materials[0].reflection, .9);
  EXPECT_FLOAT_EQ(s.materials[1].ior, 1.5);
}
TEST(Rays, Tree) {
  RayTracingScene scene;
  scene.build({}, {});
  EXPECT_TRUE(scene.nodes.empty());
  std::vector<float> v;
  std::vector<unsigned> ids{0, 0, 0};
  for (unsigned i = 0; i < 17; i++) {
    float x = i * 2;
    for (auto p : {glm::vec3(x, 0, 0), glm::vec3(x + 1, 0, 0), glm::vec3(x, 1, 0)}) {
      ids.push_back(v.size() / 9);
      v.insert(v.end(), {p.x, p.y, p.z, 1, 1, 1, 0, 0, 1});
    }
  }
  scene.build(v, ids);
  ASSERT_EQ(scene.faces.size(), 17u);
  ASSERT_GT(scene.nodes.size(), 2u);
  EXPECT_EQ(scene.nodes[0].x, 0);
  EXPECT_EQ(scene.nodes[1].x, 33);
  for (float x = -1; x < 35; x += .125f) {
    bool hit = false;
    for (size_t i = 0; i < scene.nodes.size();) {
      auto a = scene.nodes.at(i), b = scene.nodes.at(i + 1);
      if (x < a.x || x > b.x) {
        i = size_t(a.w);
        continue;
      }
      if (b.w >= 0)
        for (int j = 0; j < int(scene.nodes.at(i + 2).x); ++j) {
          float u = x - v.at(scene.faces.at(int(b.w) + j).x * 9);
          hit |= u >= 0 && u <= .75;
        }
      i += 3;
    }
    EXPECT_EQ(hit, x >= 0 && x < 34 && std::fmod(x, 2.f) <= .75f);
  }
}
}  // namespace visual_integrator
