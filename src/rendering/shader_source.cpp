#include "visual_integrator/rendering/shader_source.h"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>

#ifdef _WIN32
#include <windows.h>
#endif

namespace visual_integrator {
namespace {
std::filesystem::path executable_directory() {
#ifdef _WIN32
  std::wstring path(32768, L'\0');
  const auto size = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
  if (size == 0 || size >= path.size()) {
    throw std::runtime_error("Cannot locate executable");
  }
  path.resize(size);
  return std::filesystem::path(path).parent_path();
#else
  return std::filesystem::read_symlink("/proc/self/exe").parent_path();
#endif
}
}  // namespace

std::string load_shader_source(const char* filename) {
  static const auto directory = executable_directory() / "shaders";
  const auto path = directory / filename;
  std::ifstream file(path);
  std::ostringstream source;
  if (!file || !(source << file.rdbuf())) {
    throw std::runtime_error("Cannot read shader or file is empty: " + path.string());
  }
  return source.str();
}
}  // namespace visual_integrator
