#include "ray_renderer.h"

#include <glad/glad.h>

#include <stdexcept>

#include "visual_integrator/rendering/renderer.h"
namespace visual_integrator {
RayTracingRenderer::~RayTracingRenderer() {
  glDeleteProgram(grid_);
  glDeleteProgram(program_);
  glDeleteProgram(present_);
  glDeleteTextures(5, textures_);
  glDeleteBuffers(3, buffers_);
  glDeleteFramebuffers(1, &fbo_);
  glDeleteVertexArrays(1, &vao_);
}
void RayTracingRenderer::update(std::span<const float> v, std::span<const unsigned> i) {
  vertices_.assign(v.begin(), v.end());
  indices_.assign(i.begin(), i.end());
  low_ = glm::vec3(-.5f);
  high_ = glm::vec3(.5f);
  if (vertices_.size() >= 9) {
    low_ = high_ = glm::make_vec3(vertices_.data());
    for (size_t j = 0; j + 8 < vertices_.size(); j += 9) {
      auto p = glm::make_vec3(vertices_.data() + j);
      low_ = glm::min(low_, p);
      high_ = glm::max(high_, p);
    }
  }
  dirty_ = true;
}
void RayTracingRenderer::upload() {
  RayTracingScene scene;
  scene.build(vertices_, indices_);
  GLint limit;
  glGetIntegerv(GL_MAX_TEXTURE_BUFFER_SIZE, &limit);
  auto put = [&](int i, auto& data, GLenum format) {
    if (data.empty()) data.emplace_back(0);
    if (data.size() > size_t(limit))
      throw std::runtime_error("Mesh exceeds GPU buffer limit. Reduce grid size.");
    glBindBuffer(GL_TEXTURE_BUFFER, buffers_[i]);
    glBufferData(GL_TEXTURE_BUFFER, data.size() * 16, data.data(), GL_STATIC_DRAW);
    glBindTexture(GL_TEXTURE_BUFFER, textures_[i]);
    glTexBuffer(GL_TEXTURE_BUFFER, format, buffers_[i]);
    if (glGetError() != GL_NO_ERROR) throw std::runtime_error("Ray geometry upload failed");
  };
  count_ = scene.nodes.size();
  put(0, scene.nodes, GL_RGBA32F);
  put(1, scene.faces, GL_RGBA32UI);
  put(2, scene.attributes, GL_RGBA32F);
  glBindBuffer(GL_TEXTURE_BUFFER, 0);
  dirty_ = false;
}
void RayTracingRenderer::resize(int w, int h) {
  glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
  if (w == width_ && h == height_) return;
  width_ = height_ = 0;
  for (int i = 0; i < 2; ++i) {
    glBindTexture(GL_TEXTURE_2D, textures_[3 + i]);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, i ? GL_NEAREST : GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, i ? GL_NEAREST : GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, i ? GL_DEPTH_COMPONENT24 : GL_RGBA8, w, h, 0,
                 i ? GL_DEPTH_COMPONENT : GL_RGBA, GL_FLOAT, nullptr);
    glFramebufferTexture2D(GL_FRAMEBUFFER, i ? GL_DEPTH_ATTACHMENT : GL_COLOR_ATTACHMENT0,
                           GL_TEXTURE_2D, textures_[3 + i], 0);
  }
  if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE ||
      glGetError() != GL_NO_ERROR)
    throw std::runtime_error("Ray framebuffer unavailable");
  width_ = w;
  height_ = h;
}
void RayTracingRenderer::environment(unsigned program, const LightSettings& l, glm::mat4 mvp,
                                     glm::mat4 model, glm::vec3 bg) {
  auto loc = [&](const char* n) { return glGetUniformLocation(program, n); };
  glUniformMatrix4fv(loc("mvp"), 1, GL_FALSE, glm::value_ptr(mvp));
  glUniformMatrix4fv(loc("inverseMvp"), 1, GL_FALSE, glm::value_ptr(glm::inverse(mvp)));
  glUniformMatrix4fv(loc("model"), 1, GL_FALSE, glm::value_ptr(model));
  glUniform3fv(loc("background"), 1, glm::value_ptr(bg));
  glUniform3fv(loc("planeColor"), 1, glm::value_ptr(l.plane_color));
  glUniform3fv(loc("gridColor"), 1, glm::value_ptr(l.grid_color));
  // Lowest world height of the rotated local bounding box.
  glm::vec3 up = glm::transpose(glm::mat3(model))[1];
  auto half = (high_ - low_) * .5f;
  float step = std::max(.01f, glm::length(half) * .35f);
  float bottom = glm::dot(up, low_ + half) - glm::dot(glm::abs(up), half);
  glUniform2f(loc("ground"), bottom - .1f * step, step);
}
void RayTracingRenderer::draw_grid(Renderer& r, const LightSettings& l, glm::mat4 mvp,
                                   glm::mat4 model, glm::vec3 bg) {
  if (!grid_) grid_ = r.BuildShader("shaders/raytracing.vert", "shaders/grid.frag");
  glUseProgram(grid_);
  environment(grid_, l, mvp, model, bg);
  glDrawArrays(GL_TRIANGLES, 0, 3);
}
void RayTracingRenderer::draw(Renderer& r, LightSettings& l, glm::mat4 mvp, glm::mat4 model,
                              glm::vec3 eye, glm::vec3 front, glm::ivec4 vp, glm::vec3 bg) {
  auto& s = l.rays;
  if (!program_) program_ = r.BuildShader("shaders/raytracing.vert", "shaders/raytracing.frag");
  if (!present_)
    present_ = r.BuildShader("shaders/raytracing_present.vert", "shaders/raytracing_present.frag");
  if (!vao_) {
    glGenVertexArrays(1, &vao_);
    glGenTextures(5, textures_);
    glGenBuffers(3, buffers_);
    glGenFramebuffers(1, &fbo_);
  }
  glActiveTexture(GL_TEXTURE0);
  if (dirty_) upload();
  resize(std::max(1, int(vp.z * s.scale)), std::max(1, int(vp.w * s.scale)));
  glViewport(0, 0, width_, height_);
  glBindVertexArray(vao_);
  glUseProgram(program_);
  auto loc = [&](const char* n) { return glGetUniformLocation(program_, n); };
  auto vec = [&](const char* n, glm::vec3 v) { glUniform3fv(loc(n), 1, glm::value_ptr(v)); };
  auto inv = glm::inverse(model);
  auto local = [&](glm::vec3 p) { return glm::vec3(inv * glm::vec4(p, 1)); };
  environment(program_, l, mvp, model, bg);
  vec("eye", local(eye));
  glUniform1i(loc("showGrid"), l.show_grid);
  glUniform1f(loc("pixelAngle"), .58f / height_);
  vec("front", glm::mat3(inv) * front);
  float a = glm::radians(l.sun_yaw), b = glm::radians(l.sun_pitch);
  vec("sun", glm::mat3(inv) * glm::vec3(cos(b) * cos(a), sin(b), cos(b) * sin(a)));
  vec("lamp", local(l.point_light_pos));
  vec("lights[0]", l.sunLight ? l.sun_color : glm::vec3(0));
  vec("lights[1]", l.lamp ? l.lamp_color : glm::vec3(0));
  vec("lights[2]", l.spotlight ? l.spot_color : glm::vec3(0));
  glUniform2f(loc("cone"), cos(glm::radians(l.spot_cutoff)),
              cos(glm::radians(l.spot_outer_cutoff)));
  glUniform1f(loc("ambient"), l.back_intensity);
  glUniform1i(loc("shadows"), !l.disableShadows);
  glUniform1i(loc("nodeCount"), count_);
  glUniform1i(loc("maxDepth"), s.bounces);
  glUniform1i(loc("material"), int(s.type));
  auto& m = s.material();
  vec("color", m.color);
  glUniform1f(loc("reflection"), m.reflection);
  glUniform1f(loc("ior"), m.ior);
  glUniform1f(loc("transmission"), m.transparency);
  glUniform1f(loc("absorption"), m.absorption);
  const char* names[] = {"nodes", "faces", "vertices"};
  for (int i = 0; i < 3; i++) {
    glActiveTexture(GL_TEXTURE0 + i);
    glBindTexture(GL_TEXTURE_BUFFER, textures_[i]);
    glUniform1i(loc(names[i]), i);
  }
  glDepthFunc(GL_ALWAYS);
  glDrawArrays(GL_TRIANGLES, 0, 3);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glViewport(vp.x, vp.y, vp.z, vp.w);
  glUseProgram(present_);
  for (int i = 1; i >= 0; i--) {
    glActiveTexture(GL_TEXTURE0 + i);
    glBindTexture(GL_TEXTURE_2D, textures_[3 + i]);
    glUniform1i(glGetUniformLocation(present_, i ? "depthMap" : "imageMap"), i);
  }
  glDrawArrays(GL_TRIANGLES, 0, 3);
  glDepthFunc(GL_LESS);
}
}  // namespace visual_integrator
