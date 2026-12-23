#define GL_GLEXT_PROTOTYPES
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GL/glcorearb.h>
#include <gtest/gtest.h>

#include <fstream>
#include <iterator>

#include "visual_integrator/mathcore/meshBuilder.h"
#include "visual_integrator/rendering/renderer.h"

// The production renderer loads entry points via GLFW. Use the active EGL
// context in this Linux-only test target, without requiring a window server.
extern "C" auto __wrap_glfwGetProcAddress(const char* name) { return eglGetProcAddress(name); }

namespace {
class ShadowTest : public testing::Test {
 protected:
  EGLDisplay display = EGL_NO_DISPLAY;
  EGLSurface surface = EGL_NO_SURFACE;
  EGLContext context = EGL_NO_CONTEXT;
  void SetUp() override {
    display = eglGetPlatformDisplay(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, nullptr);
    if (!eglInitialize(display, nullptr, nullptr) || !eglBindAPI(EGL_OPENGL_API)) GTEST_SKIP();
    EGLConfig config;
    EGLint count;
    const EGLint attr[] = {EGL_SURFACE_TYPE,
                           EGL_PBUFFER_BIT,
                           EGL_RENDERABLE_TYPE,
                           EGL_OPENGL_BIT,
                           EGL_DEPTH_SIZE,
                           24,
                           EGL_RED_SIZE,
                           8,
                           EGL_NONE};
    if (!eglChooseConfig(display, attr, &config, 1, &count) || !count) GTEST_SKIP();
    const EGLint size[] = {EGL_WIDTH, 256, EGL_HEIGHT, 256, EGL_NONE};
    surface = eglCreatePbufferSurface(display, config, size);
    context = eglCreateContext(display, config, EGL_NO_CONTEXT, nullptr);
    if (!surface || !context || !eglMakeCurrent(display, surface, surface, context)) GTEST_SKIP();
  }
  void TearDown() override {
    if (display) {
      eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
      if (context) eglDestroyContext(display, context);
      if (surface) eglDestroySurface(display, surface);
      eglTerminate(display);
    }
  }
};

TEST_F(ShadowTest, SmoothTerminatorStillRespectsOccluders) {
  GLuint program = glCreateProgram();
  auto attach = [&](GLenum type, const std::string& code) {
    GLuint shader = glCreateShader(type);
    auto source = code.c_str();
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    glAttachShader(program, shader);
    glDeleteShader(shader);
  };
  // The triangle faces +Z. Its interpolated normal tilts toward a grazing light.
  attach(GL_VERTEX_SHADER, R"(#version 330 core
 out vec3 Color, FragPos, Normal;
 void main(){
 vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2)*2.-1.;
 gl_Position=vec4(p,0,1);
 FragPos=vec3(p,0);
 Normal=vec3(.3,0,.4);
 Color=vec3(1);
 })");
  std::ifstream file(SHADER_DIR "lightshader.frag");
  ASSERT_TRUE(file);
  attach(GL_FRAGMENT_SHADER, std::string(std::istreambuf_iterator<char>(file), {}));
  glLinkProgram(program);
  GLint linked;
  glGetProgramiv(program, GL_LINK_STATUS, &linked);
  char log[1024] = {};
  glGetProgramInfoLog(program, sizeof(log), nullptr, log);
  ASSERT_TRUE(linked) << log;
  glUseProgram(program);
  auto location = [&](const char* name) { return glGetUniformLocation(program, name); };
  glUniform1i(location("shadowMapLamp"), 1);
  glUniform1i(location("useSun"), 1);
  glUniform1f(location("diffuseStrength"), 1);
  glUniform3f(location("viewPos"), 0, 0, 5);
  glUniform3f(location("dirLight.color"), 1, 1, 1);
  float identity[] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
  glUniformMatrix4fv(location("dirLight.lightSpaceMatrix"), 1, GL_FALSE, identity);
  GLuint vao, fbo, buffer, map;
  glGenVertexArrays(1, &vao);
  glBindVertexArray(vao);
  glGenFramebuffers(1, &fbo);
  glBindFramebuffer(GL_FRAMEBUFFER, fbo);
  glGenRenderbuffers(1, &buffer);
  glBindRenderbuffer(GL_RENDERBUFFER, buffer);
  glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, 3, 3);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, buffer);
  glViewport(0, 0, 3, 3);
  glGenTextures(1, &map);
  glBindTexture(GL_TEXTURE_2D, map);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
  auto brightness = [&](float z, float depth) {
    glUniform3f(location("dirLight.direction"), 1, 0, z);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, 1, 1, 0, GL_DEPTH_COMPONENT, GL_FLOAT,
                 &depth);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    float red = 0;
    glReadPixels(1, 1, 1, 1, GL_RED, GL_FLOAT, &red);
    return red;
  };
  EXPECT_NEAR(brightness(-.01f, 1), .592f, .005f);
  EXPECT_NEAR(brightness(.01f, 1), .608f, .005f);
  EXPECT_EQ(brightness(-.01f, 0), 0);
  glUniform1i(location("debugView"), 4);
  EXPECT_EQ(brightness(-.01f, 1), 1);
  EXPECT_EQ(brightness(-.01f, 0), 0);
  glUniform1i(location("debugView"), 1);
  EXPECT_NEAR(brightness(0, 0), .8f, .005f);
  glUniform3f(location("viewPos"), 0, 0, -5);
  EXPECT_NEAR(brightness(0, 0), .8f, .005f);
  glUniform1i(location("debugView"), 2);
  EXPECT_NEAR(brightness(0, 0), .5f, .005f);
  // In light space the receiver rises by 0.05 per texel along U.
  identity[2] = .45f;
  glUniformMatrix4fv(location("dirLight.lightSpaceMatrix"), 1, GL_FALSE, identity);
  glUniform1i(location("debugView"), 4);
  glUniform3f(location("settings[0].biasRadius"), .0001f, 0, 2);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  float plane[81];
  for (int i = 0; i < 81; i++) plane[i] = .5f + .05f * (i % 9 - 4);
  auto visibility = [&]() {
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, 9, 9, 0, GL_DEPTH_COMPONENT, GL_FLOAT,
                 plane);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    float v;
    glReadPixels(1, 1, 1, 1, GL_RED, GL_FLOAT, &v);
    return v;
  };
  EXPECT_LT(visibility(), .8f);
  glUniform1i(location("settings[0].rpdb"), 1);
  EXPECT_EQ(visibility(), 1);
  glUniform1i(location("settings[0].poisson"), 1);
  EXPECT_EQ(visibility(), 1);
  for (float& z : plane) z -= .15f;
  EXPECT_EQ(visibility(), 0);
  identity[5] = 0;  // Singular UV gradient must fall back to ordinary comparison.
  glUniformMatrix4fv(location("dirLight.lightSpaceMatrix"), 1, GL_FALSE, identity);
  EXPECT_EQ(visibility(), 0);
  // At the +X/+Z seam half the taps see an occluder, the others see clear sky.
  GLuint cube;
  glGenTextures(1, &cube);
  glActiveTexture(GL_TEXTURE1);
  glBindTexture(GL_TEXTURE_CUBE_MAP, cube);
  glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  for (int face = 0; face < 6; face++) {
    for (float& z : plane) z = face == 0 ? 0.f : 1.f;
    glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, 0, GL_DEPTH_COMPONENT24, 9, 9, 0,
                 GL_DEPTH_COMPONENT, GL_FLOAT, plane);
  }
  glActiveTexture(GL_TEXTURE0);
  glUniform1i(location("debugLight"), 1);
  glUniform1f(location("pointShadowFarPlane"), 10);
  glUniform3f(location("pointLight.position"), -1, 0, -1);
  glUniform3f(location("settings[1].biasRadius"), 0, 0, 2);
  for (int poisson : {0, 1}) {
    glUniform1i(location("settings[1].poisson"), poisson);
    EXPECT_NEAR(visibility(), .5f, .2f);
  }
  EXPECT_EQ(glGetError(), GL_NO_ERROR);
}
TEST_F(ShadowTest, MeshDiagnosticsAndDepthPreview) {
  using namespace visual_integrator;
  MeshParameters params;
  MeshBuilder mesh;
  mesh.SetMeshParams(&params);
  mesh.SetSurface("2");
  mesh.SetArea("");
  mesh.Build();
  LightSettings l;
  Renderer renderer;
  renderer.SetLightData(&l);
  renderer.SetSize(256, 256, 0);
  renderer.UpdateMesh(mesh.GetVertices(), mesh.GetIndices());
  renderer.FitCameraToBounds(mesh.GetBounds());
  l.sunLight = false;
  l.sun_yaw = 90;
  l.sun_pitch = 0;
  l.point_light_pos = {0, 1, 8};
  auto render = [&](DebugView mode) {
    l.debugView = mode;
    renderer.BuildViewMatrixs();
    renderer.render_frame();
    EXPECT_EQ(glGetError(), GL_NO_ERROR);
  };
  auto red = [](int y) {
    float pixel;
    glReadPixels(102, y, 1, 1, GL_RED, GL_FLOAT, &pixel);
    return pixel;
  };
  render(DebugView::DiffuseOnly);
  EXPECT_NEAR(red(132), 1, .01);
  EXPECT_NEAR(red(140), 1, .01);
  render(DebugView::NormalDifference);
  EXPECT_NEAR(red(132), 0, .01);
  for (auto light : {DebugLight::Sun, DebugLight::Lamp, DebugLight::Spotlight}) {
    l.debugLight = light;
    render(DebugView::ShadowVisibility);
    EXPECT_GT(red(132), .95);
    l.cubeFace = 5;
    render(DebugView::ShadowDepth);
    glBindTexture(GL_TEXTURE_2D, l.depthPreview);
    std::vector<unsigned char> map(512 * 512);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RED, GL_UNSIGNED_BYTE, map.data());
    EXPECT_LT(*std::min_element(map.begin(), map.end()), 255);
    l.wireframeOverlay = true;
    render(DebugView::ShadowVisibility);
    l.wireframeOverlay = false;
    GLint mode[2];
    glGetIntegerv(GL_POLYGON_MODE, mode);
    EXPECT_EQ(mode[0], GL_FILL);
    EXPECT_FALSE(glIsEnabled(GL_POLYGON_OFFSET_LINE));
  }
  EXPECT_FALSE(l.sunLight || l.lamp || l.spotlight);

  // The free camera starts inside this box. Back away to see the same wall,
  // then move sideways. The directional diffuse term must not change.
  l.lightgame = true;
  l.debugLight = DebugLight::Sun;
  renderer.MoveCamera(-1, 0, -.1f, 4);
  render(DebugView::DiffuseOnly);
  EXPECT_NEAR(red(128), 1, .01);
  renderer.MoveCamera(0, -.5f, 0, 1);
  render(DebugView::DiffuseOnly);
  EXPECT_NEAR(red(128), 1, .01);
  l.lamp = l.spotlight = l.sunLight = true;
  render(DebugView::Shaded);
  l.disableShadows = true;
  render(DebugView::Shaded);
}
}  // namespace

TEST_F(ShadowTest, RayTracingSwitchAndMaterials) {
  using namespace visual_integrator;
  Renderer r;
  LightSettings l;
  r.SetLightData(&l);
  r.SetSize(256, 256, 0);
  r.SetVideoData();
  l.sun_yaw = 90;
  l.sun_pitch = 0;
  l.rays.enabled = true;
  r.BuildViewMatrixs();
  auto sample = [&]() {
    r.render_frame();
    float rgb[3]{};
    glReadPixels(102, 128, 1, 1, GL_RGB, GL_FLOAT, rgb);
    EXPECT_TRUE(l.rays.error.empty()) << l.rays.error;
    EXPECT_EQ(glGetError(), GL_NO_ERROR);
    return rgb[0];
  };
  float metal = sample();
  EXPECT_GT(metal, .4);
  l.rays.type = MaterialType::Stone;
  float stone = sample();
  EXPECT_LT(stone, metal);
  l.rays.type = MaterialType::Glass;
  l.rays.scale = .5;
  l.sunLight = false;
  float glass = sample();
  l.rays.material().absorption = 3;
  EXPECT_LT(sample(), glass);
  l.lightgame = true;
  r.MoveCamera(0, -1, -1, .8);
  r.BuildViewMatrixs();
  sample();
  l.wireframeOverlay = true;
  sample();
  l.wireframeOverlay = false;
  l.debugView = DebugView::SmoothNormals;
  sample();
  l.debugView = DebugView::Shaded;
  r.UpdateMesh({}, {});
  EXPECT_NEAR(sample(), 42 * .2 / 255, .005);
  l.rays.enabled = false;
  sample();
}

TEST_F(ShadowTest, RayMeshAndOcclusion) {
  using namespace visual_integrator;
  Renderer r;
  LightSettings l;
  r.SetLightData(&l);
  r.SetSize(160, 128, 0);
  MeshParameters params;
  MeshBuilder mesh;
  mesh.SetMeshParams(&params);
  mesh.SetSurface("2");
  mesh.SetArea("");
  l.rays.enabled = true;
  l.rays.scale = 1;
  l.rays.type = MaterialType::Stone;
  for (int n : {8, 80, 256}) {
    params.CountNodes = n;
    mesh.Build();
    r.UpdateMesh(mesh.GetVertices(), mesh.GetIndices());
    r.FitCameraToBounds(mesh.GetBounds());
    r.BuildViewMatrixs();
    r.render_frame();
    EXPECT_TRUE(l.rays.enabled) << l.rays.error;
    EXPECT_EQ(glGetError(), GL_NO_ERROR);
  }
  // A blocker beside the viewing ray lies between the lamp and the white wall.
  std::vector<float> v;
  std::vector<unsigned> ids;
  auto quad = [&](float x, float z, float size) {
    unsigned i = v.size() / 9;
    for (auto p : {glm::vec2(-1, -1), glm::vec2(1, -1), glm::vec2(1, 1), glm::vec2(-1, 1)})
      v.insert(v.end(), {x + p.x * size, p.y * size, z, 1, 1, 1, 0, 0, 1});
    ids.insert(ids.end(), {i, i + 1, i + 2, i, i + 2, i + 3});
  };
  quad(0, 0, 3);
  quad(1, 1, .65);
  r.UpdateMesh(v, ids);
  l.sunLight = false;
  l.lamp = true;
  l.point_light_pos = {2, 0, 2};
  l.rays.material().reflection = 0;
  l.back_intensity = 0;
  r.BuildViewMatrixs();
  auto sample = [&]() {
    r.render_frame();
    float pixel;
    glReadPixels(64, 64, 1, 1, GL_RED, GL_FLOAT, &pixel);
    EXPECT_EQ(glGetError(), GL_NO_ERROR);
    return pixel;
  };
  EXPECT_LT(sample(), .02);
  l.disableShadows = true;
  EXPECT_GT(sample(), .25);
  l.disableShadows = false;
  l.lamp = false;
  l.spotlight = true;
  EXPECT_GT(sample(), .05);
}

TEST_F(ShadowTest, GridAndBackgroundColors) {
  using namespace visual_integrator;
  Renderer r;
  LightSettings l;
  r.SetLightData(&l);
  r.SetSize(256, 256, 0);
  r.UpdateMesh({}, {});
  l.background = {1, 0, 0};
  l.plane_color = l.grid_color = {0, 1, 0};
  for (bool trace : {false, true}) {
    l.rays.enabled = trace;
    for (bool show : {true, false}) {
      l.show_grid = show;
      r.render_frame();
      float rgb[3];
      glReadPixels(100, 20, 1, 1, GL_RGB, GL_FLOAT, rgb);
      EXPECT_NEAR(rgb[1], show ? 1 : 0, .01);
      glReadPixels(100, 230, 1, 1, GL_RGB, GL_FLOAT, rgb);
      EXPECT_NEAR(rgb[0], 1, .01);
      EXPECT_EQ(l.rays.enabled, trace);
      EXPECT_EQ(glGetError(), GL_NO_ERROR);
    }
  }
}

TEST_F(ShadowTest, SecondaryRaysSeePlane) {
  using namespace visual_integrator;
  Renderer r;
  LightSettings l;
  r.SetLightData(&l);
  r.SetSize(256, 256, 0);
  r.SetVideoData();
  r.BuildViewMatrixs();
  l.rays.enabled = true;
  l.rays.scale = 1;
  l.sunLight = false;
  l.background = glm::vec3(0);
  l.plane_color = l.grid_color = glm::vec3(1);
  l.back_intensity = 0;
  // The lower front face reflects down. A transmitted ray exits through
  // the back face and reaches the floor further away.
  for (auto type : {MaterialType::Metal, MaterialType::Glass}) {
    l.rays.type = type;
    auto sample = [&](bool enabled) {
      l.show_grid = enabled;
      r.render_frame();
      float pixel;
      glReadPixels(102, 90, 1, 1, GL_RED, GL_FLOAT, &pixel);
      EXPECT_EQ(glGetError(), GL_NO_ERROR);
      EXPECT_TRUE(l.rays.enabled);
      return pixel;
    };
    EXPECT_LT(sample(false), .01);
    EXPECT_GT(sample(true), .4);
  }
}
