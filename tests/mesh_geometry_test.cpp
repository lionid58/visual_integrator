#include <gtest/gtest.h>

#include <glm/glm.hpp>

#include "visual_integrator/mathcore/meshBuilder.h"

namespace visual_integrator {
namespace {
class MeshGeometry : public testing::Test {
 protected:
  MeshParameters params;
  MeshBuilder mesh;
  void build(const char* function, const char* area = "") {
    params.CountNodes = 8;
    mesh.SetMeshParams(&params);
    mesh.SetSurface(function);
    mesh.SetArea(area);
    mesh.Build();
  }
  glm::vec3 attr(unsigned id, int offset = 0) {
    auto p = mesh.GetVertices().data() + 9 * id + offset;
    return {p[0], p[1], p[2]};
  }
};
TEST_F(MeshGeometry, InclinedSurfaceNormal) {
  build("2+x+y");
  EXPECT_LT(glm::distance(attr(40, 6), glm::normalize(glm::vec3(-1, 1, 1))), 1e-5f);
}
TEST_F(MeshGeometry, SeparateFlatWallsAndProjection) {
  build("1");
  auto& ids = mesh.GetIndices();
  ASSERT_EQ(mesh.GetProjXYVertices().size(), 32 * 12u);
  ASSERT_EQ(mesh.GetVertices().size(), (162 + 4 * 32) * 9u);
  for (unsigned i = 0; i < 81; i++) {
    EXPECT_EQ(attr(i, 6), glm::vec3(0, 1, 0));
    EXPECT_EQ(attr(i + 81, 6), glm::vec3(0, -1, 0));
  }
  for (unsigned i = 0; i < 32; i++) {
    unsigned start = 162 + 4 * i;
    for (unsigned j = 0; j < 6; j++) {
      auto id = ids.at(768 + 6 * i + j);
      EXPECT_GE(id, start);
      EXPECT_LT(id, start + 4);
      EXPECT_EQ(attr(id, 6), attr(start, 6));
      EXPECT_GT(glm::dot(attr(id), attr(id, 6)), 0);
    }
  }
}
TEST_F(MeshGeometry, WindingMatchesNormals) {
  for (auto area :
       {"", "x^2+y^2<8.5", "x^2+y^2<10;x^2+y^2>2", "(x-.625)*(y-.625)>0", "(x-.625)*(y-.625)<0"}) {
    build("1", area);
    auto& ids = mesh.GetIndices();
    for (size_t i = 0; i < ids.size(); i += 3) {
      auto a = attr(ids[i]);
      auto n = glm::cross(attr(ids[i + 1]) - a, attr(ids[i + 2]) - a);
      if (glm::length(n) > 0) {
        EXPECT_GT(glm::dot(n, attr(ids[i], 6)), 0) << area;
      }
    }
  }
}
}  // namespace
}  // namespace visual_integrator

TEST(MeshWall, NegativeSegmentMatchesWinding) {
  visual_integrator::MeshParameters params;
  params.CountNodes = 8;
  visual_integrator::MeshBuilder mesh;
  mesh.SetMeshParams(&params);
  mesh.SetSurface("-1");
  mesh.SetArea("");
  mesh.Build();
  const auto& v = mesh.GetVertices();
  for (size_t i = 162 * 9; i < v.size(); i += 9)
    EXPECT_LT(v[i] * v[i + 6] + v[i + 2] * v[i + 8], 0);
}
