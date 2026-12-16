#include <gtest/gtest.h>

#include "visual_integrator/rendering/shader_source.h"

TEST(ShaderSources, LoadsAllRenderingStages) {
  for (const char* file :
       {"shader.vert", "shader.frag", "lightshader.vert", "lightshader.frag", "shadow.vert",
        "shadow.frag", "point_shadow.vert", "point_shadow.frag"}) {
    SCOPED_TRACE(file);
    const auto source = visual_integrator::load_shader_source(file);
    EXPECT_TRUE(source.starts_with("#version 330 core"));
    EXPECT_NE(source.find("void main"), std::string::npos);
  }
}
