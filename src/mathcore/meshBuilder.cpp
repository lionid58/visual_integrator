#include "visual_integrator/mathcore/meshBuilder.h"

#include <glm/glm.hpp>
#include <ranges>

namespace visual_integrator {
namespace {
glm::vec3 to_render_space(glm::vec3 v) { return {v.x, v.z, -v.y}; }
}  // namespace

int MeshBuilder::SetSurface(const std::string& strFunc) {
  surfaceParser.ParseFunc(strFunc);
  return 0;
}
int MeshBuilder::SetArea(const std::string& rawText) {
  areaParser.ParseArea(rawText);
  return 0;
}
void MeshBuilder::GetCoordSteps() {
  x_min = localMeshParams->x_section[0], x_max = localMeshParams->x_section[1];
  y_min = localMeshParams->y_section[0], y_max = localMeshParams->y_section[1];
  stepX = (x_max - x_min) / localMeshParams->CountNodes;
  stepY = (y_max - y_min) / localMeshParams->CountNodes;
}

void MeshBuilder::InitMesh() {
  surfacePoints.clear();
  int nodesCount = localMeshParams->CountNodes + 1;
  mesh.assign(nodesCount, std::vector<int>(nodesCount, -1));

  int nextVertexId = 0;
  GetCoordSteps();

  for (int i = 0; i < nodesCount; i++) {
    double x = x_min + stepX * i;
    for (int j = 0; j < nodesCount; j++) {
      double y = y_min + stepY * j;
      double z = surfaceParser.Evaluate(x, y, 0);
      if (std::isfinite(z) && areaParser.IsInside(x, y, z)) {
        mesh[i][j] = nextVertexId++;
        surfacePoints.push_back(Point3D(x, y, z));
      }
    }
  }
}

void MeshBuilder::TriangulateSurface() {
  surfaceIndices.clear();
  borderEdges.clear();
  /*
      i_j1 (i, j+1) ----- i1_j1 (i+1, j+1)
      |                    |
      ij (i, j)     -----  i1_j (i+1, j)
  */
  unsigned int poly[6];

  for (int i = 0; i < localMeshParams->CountNodes; i++) {
    for (int j = 0; j < localMeshParams->CountNodes; j++) {
      int id[4] = {mesh[i][j], mesh[i + 1][j], mesh[i + 1][j + 1], mesh[i][j + 1]};
      // весь квадрат вне области
      if (id[0] == -1 && id[1] == -1 && id[2] == -1 && id[3] == -1) continue;
      Point2D coord[4] = {GetNodeCoord(i, j), GetNodeCoord(i + 1, j), GetNodeCoord(i + 1, j + 1),
                          GetNodeCoord(i, j + 1)};

      // отчищаем массив poly
      for (int tmp_i = 0; tmp_i < 6; tmp_i++) poly[tmp_i] = 0;
      int polySize = 0;
      bool hasExit = false;
      bool hasEnter = false;
      unsigned int exitId = 0;
      unsigned int enterId = 0;

      for (int k = 0; k < 4; k++) {
        int next = (k + 1) % 4;

        bool isGridBorder = (k == 0 && j == 0) ||
                            (k == 1 && i == localMeshParams->CountNodes - 1) ||
                            (k == 2 && j == localMeshParams->CountNodes - 1) || (k == 3 && i == 0);

        // если угол нутри добавим его
        if (id[k] != -1) {
          poly[polySize++] = static_cast<unsigned int>(id[k]);
        }

        // если один из концов внтри, а другой снаружи
        if ((id[k] != -1) != (id[next] != -1)) {
          Point3D borderPt =
              (id[k] != -1) ? dichotomy(coord[k], coord[next]) : dichotomy(coord[next], coord[k]);

          unsigned int newId = static_cast<unsigned int>(surfacePoints.size());
          surfacePoints.push_back(borderPt);
          poly[polySize++] = newId;

          if (id[k] != -1) {
            // Переход: внутри -> снаружи
            exitId = newId;
            hasExit = true;
            if (isGridBorder) {
              borderEdges.push_back({static_cast<unsigned int>(id[k]), newId});
            }
          } else {
            // Переход: снаружи -> внутри
            enterId = newId;
            hasEnter = true;
            if (isGridBorder) {
              borderEdges.push_back({newId, static_cast<unsigned int>(id[next])});
            }
          }
        } else if (id[k] != -1 && isGridBorder) {
          // Оба конца внутри и лежат на внешнем краю сетки
          borderEdges.push_back(
              {static_cast<unsigned int>(id[k]), static_cast<unsigned int>(id[next])});
        }
      }

      if (polySize == 6) {
        // Редкий седловой случай (2 противоположных угла внутри):
        // строим 2 отдельных треугольника по углам
        if (id[0] != -1) {
          surfaceIndices.push_back(poly[5]);
          surfaceIndices.push_back(poly[0]);
          surfaceIndices.push_back(poly[1]);

          surfaceIndices.push_back(poly[2]);
          surfaceIndices.push_back(poly[3]);
          surfaceIndices.push_back(poly[4]);

          borderEdges.push_back({poly[1], poly[5]});
          borderEdges.push_back({poly[4], poly[2]});
        } else {
          surfaceIndices.push_back(poly[0]);
          surfaceIndices.push_back(poly[1]);
          surfaceIndices.push_back(poly[2]);

          surfaceIndices.push_back(poly[3]);
          surfaceIndices.push_back(poly[4]);
          surfaceIndices.push_back(poly[5]);

          borderEdges.push_back({poly[2], poly[0]});
          borderEdges.push_back({poly[5], poly[3]});
        }
      } else {
        // Все остальные случаи (3, 4 или 5 вершин — включая полный квадрат!)
        // Разбиваем «веером» от poly[0]
        for (int t = 1; t < polySize - 1; ++t) {
          surfaceIndices.push_back(poly[0]);
          surfaceIndices.push_back(poly[t]);
          surfaceIndices.push_back(poly[t + 1]);
        }
        // Отрезок границы внутри ячейки всегда идёт от точки выхода к точке
        // входа
        if (hasExit && hasEnter) {
          borderEdges.push_back({exitId, enterId});
        }
      }
    }
  }
}

void MeshBuilder::BuildBottomAndWalls() {
  const unsigned int topVertexCount = static_cast<unsigned int>(surfacePoints.size());
  const size_t topIndexCount = surfaceIndices.size();

  if (topVertexCount == 0) return;

  pointsNormals.resize(2 * topVertexCount, glm::vec3(0, 0, -1));
  // Проецируем все верхние вершины на плоскость z = 0
  surfacePoints.reserve(topVertexCount * 2 + 4 * borderEdges.size());
  for (unsigned int i = 0; i < topVertexCount; ++i) {
    Point3D pt = surfacePoints[i];
    surfacePoints.emplace_back(pt.x, pt.y, 0.0);
  }

  // Триангуляция дна (обратный порядок вершин -> нормаль смотрит вниз)
  surfaceIndices.reserve(topIndexCount * 2 + borderEdges.size() * 6);
  for (size_t i = 0; i < topIndexCount; i += 3) {
    unsigned int a = surfaceIndices[i] + topVertexCount;
    unsigned int b = surfaceIndices[i + 1] + topVertexCount;
    unsigned int c = surfaceIndices[i + 2] + topVertexCount;

    surfaceIndices.push_back(a);
    surfaceIndices.push_back(c);
    surfaceIndices.push_back(b);
  }

  // Вертикальные боковые стенки по контуру области
  for (const auto& [topA, topB] : borderEdges) {
    // Keep the contour indices for XY projection. Each wall has a hard edge.
    const auto a = surfacePoints[topA];
    const auto b = surfacePoints[topB];
    // Below the base the same indices wind in reverse. A crossing segment
    // still straddles z = 0, so no single normal can match both triangles.
    glm::vec3 outward(b.y - a.y, a.x - b.x, 0);
    if (a.z <= 0 && b.z <= 0) outward = -outward;
    pointsNormals.insert(pointsNormals.end(), 4,
                         glm::length(outward) > 0 ? glm::normalize(outward) : glm::vec3(0));
    const auto first = static_cast<unsigned int>(surfacePoints.size());
    for (auto id : {topA, topB, topA + topVertexCount, topB + topVertexCount}) {
      surfacePoints.push_back(surfacePoints[id]);
    }
    surfaceIndices.insert(surfaceIndices.end(),
                          {first, first + 2, first + 3, first, first + 3, first + 1});
  }
}

Point3D MeshBuilder::dichotomy(Point2D inside, Point2D outside) {
  int iterations = 16;
  double bestZ = surfaceParser.Evaluate(inside.x, inside.y, 0.0);

  for (int k = 0; k < iterations; ++k) {
    Point2D mid((inside.x + outside.x) * 0.5, (inside.y + outside.y) * 0.5);
    double z = surfaceParser.Evaluate(mid.x, mid.y, 0.0);

    if (std::isfinite(z) && areaParser.IsInside(mid.x, mid.y, z)) {
      inside = mid;
      bestZ = z;
    } else {
      outside = mid;
    }
  }

  return Point3D(inside.x, inside.y, bestZ);
}

Point2D MeshBuilder::GetNodeCoord(int i, int j) const {
  return Point2D(x_min + stepX * i, y_min + stepY * j);
}

void MeshBuilder::Build() {
  InitMesh();
  TriangulateSurface();
  ComputeNormals();
  BuildBottomAndWalls();
  PackVertices();
}

void MeshBuilder::PackVertices() {
  renderVertices.clear();
  projXYVertices.clear();
  projXZVertices.clear();
  projYZVertices.clear();

  if (surfacePoints.empty()) {
    bounds = MeshBounds{};
    return;
  }

  renderVertices.reserve(surfacePoints.size() * 9);

  glm::vec3 minPt(std::numeric_limits<float>::max());
  glm::vec3 maxPt(std::numeric_limits<float>::lowest());
  glm::vec3 mathMinPt(std::numeric_limits<float>::max());
  glm::vec3 mathMaxPt(std::numeric_limits<float>::lowest());

  for (const auto& [pt, n] : std::views::zip(surfacePoints, pointsNormals)) {
    float mx = static_cast<float>(pt.x);
    float my = static_cast<float>(pt.y);
    float mz = static_cast<float>(pt.z);

    mathMinPt.x = std::min(mathMinPt.x, mx);
    mathMinPt.y = std::min(mathMinPt.y, my);
    mathMinPt.z = std::min(mathMinPt.z, mz);

    mathMaxPt.x = std::max(mathMaxPt.x, mx);
    mathMaxPt.y = std::max(mathMaxPt.y, my);
    mathMaxPt.z = std::max(mathMaxPt.z, mz);

    const auto position = to_render_space({mx, my, mz});

    minPt.x = std::min(minPt.x, position.x);
    minPt.y = std::min(minPt.y, position.y);
    minPt.z = std::min(minPt.z, position.z);

    maxPt.x = std::max(maxPt.x, position.x);
    maxPt.y = std::max(maxPt.y, position.y);
    maxPt.z = std::max(maxPt.z, position.z);

    renderVertices.push_back(position.x);
    renderVertices.push_back(position.y);
    renderVertices.push_back(position.z);

    renderVertices.push_back(r);
    renderVertices.push_back(g);
    renderVertices.push_back(b);

    const auto normal = to_render_space(n);
    renderVertices.insert(renderVertices.end(), {normal.x, normal.y, normal.z});
    bounds.mathMin = mathMinPt;
    bounds.mathMax = mathMaxPt;
  }

  bounds.center = (minPt + maxPt) * 0.5f;
  bounds.radius = glm::length(maxPt - bounds.center);

  projXYVertices.reserve(borderEdges.size() * 12);
  for (const auto& [topA, topB] : borderEdges) {
    const Point3D& pA = surfacePoints[topA];
    const Point3D& pB = surfacePoints[topB];
    projXYVertices.push_back(static_cast<float>(pA.x));
    projXYVertices.push_back(static_cast<float>(pA.y));
    projXYVertices.push_back(0.0f);
    projXYVertices.push_back(r);
    projXYVertices.push_back(g);
    projXYVertices.push_back(b);

    projXYVertices.push_back(static_cast<float>(pB.x));
    projXYVertices.push_back(static_cast<float>(pB.y));
    projXYVertices.push_back(0.0f);
    projXYVertices.push_back(r);
    projXYVertices.push_back(g);
    projXYVertices.push_back(b);
  }

  BuildSideProjection(0, projXZVertices);  // проекция на XZ
  BuildSideProjection(1, projYZVertices);  // проекция на YZ
}

void MeshBuilder::SetMeshParams(MeshParameters* meshParams) { localMeshParams = meshParams; }

void MeshBuilder::ComputeNormals() {
  pointsNormals = std::vector<glm::vec3>(surfacePoints.size(), {0, 0, 0});
  for (const auto& triangelInd : surfaceIndices | std::views::chunk(3)) {
    auto normal =
        glm::cross(surfacePoints.at(triangelInd[1]).get() - surfacePoints.at(triangelInd[0]).get(),
                   surfacePoints.at(triangelInd[2]).get() - surfacePoints.at(triangelInd[0]).get());
    for (const auto& ind : triangelInd) {
      pointsNormals.at(ind) += normal;
    }
  }
  for (auto& normal : pointsNormals) {
    normal = glm::length(normal) > 0 ? glm::normalize(normal) : glm::vec3(0, 0, 1);
  }
}

SliceRenderData MeshBuilder::BuildSliceData(SliceSettings& slice) {
  SliceRenderData out;
  if (!slice.enabled || surfacePoints.empty()) return out;

  auto push3D = [&](float x1, float y1, float z1, float x2, float y2, float z2, float cr, float cg,
                    float cb) {
    // Перевод математических (x, y, z) в OpenGL (x, z, -y)
    out.lines3D.insert(out.lines3D.end(), {x1, z1, -y1, cr, cg, cb, x2, z2, -y2, cr, cg, cb});
  };

  auto push2D = [&](int slot, float u1, float v1, float u2, float v2, float cr, float cg,
                    float cb) {
    out.projLines[slot].insert(out.projLines[slot].end(),
                               {u1, v1, 0.0f, cr, cg, cb, u2, v2, 0.0f, cr, cg, cb});
  };

  auto pushRect2D = [&](int slot, float u0, float u1, float v0, float v1, float cr, float cg,
                        float cb) {
    push2D(slot, u0, v0, u1, v0, cr, cg, cb);
    push2D(slot, u1, v0, u1, v1, cr, cg, cb);
    push2D(slot, u1, v1, u0, v1, cr, cg, cb);
    push2D(slot, u0, v1, u0, v0, cr, cg, cb);
  };

  // Поиск допустимого диапазона [domMin, domMax] и глобального максимума |f| вдоль 1D-прямой
  struct Extremum1D {
    bool found = false;
    float domMin = 0.0f;
    float domMax = 0.0f;
    float uBest = 0.0f;
    float zBest = 0.0f;
  };

  auto findExtremum1D = [&](bool varyY, float fixedCoord, float uMin, float uMax) -> Extremum1D {
    Extremum1D res;
    res.domMin = uMin;
    res.domMax = uMax;
    res.uBest = 0.5f * (uMin + uMax);
    if (uMax <= uMin + 1e-7f) return res;

    auto evalValid = [&](double u, double& outZ) -> bool {
      double x = varyY ? static_cast<double>(fixedCoord) : u;
      double y = varyY ? u : static_cast<double>(fixedCoord);
      double z = surfaceParser.Evaluate(x, y, 0.0);
      if (!std::isfinite(z) || !areaParser.IsInside(x, y, z)) return false;
      outZ = z;
      return true;
    };

    // Уточнение границы области дихотомией
    auto bisectBorder = [&](double uIn, double uOut, double& outU, double& outZ) {
      outU = uIn;
      evalValid(uIn, outZ);
      double a = uIn, b = uOut;
      for (int it = 0; it < 16; ++it) {
        double m = 0.5 * (a + b);
        double zm = 0.0;
        if (evalValid(m, zm)) {
          a = m;
          outU = m;
          outZ = zm;
        } else {
          b = m;
        }
      }
    };

    // Уточнение локального максимума |f| методом золотого сечения
    auto goldenMaxAbs = [&](double a, double b, double& outU, double& outZ) -> bool {
      constexpr double phi = 0.6180339887498949;
      double c = b - phi * (b - a);
      double d = a + phi * (b - a);
      double zc = 0.0, zd = 0.0;
      double fc = evalValid(c, zc) ? std::abs(zc) : -1.0;
      double fd = evalValid(d, zd) ? std::abs(zd) : -1.0;

      for (int it = 0; it < 32; ++it) {
        if (fc < fd) {
          a = c;
          c = d;
          fc = fd;
          d = a + phi * (b - a);
          fd = evalValid(d, zd) ? std::abs(zd) : -1.0;
        } else {
          b = d;
          d = c;
          fd = fc;
          c = b - phi * (b - a);
          fc = evalValid(c, zc) ? std::abs(zc) : -1.0;
        }
      }
      double mid = 0.5 * (a + b);
      if (evalValid(mid, outZ)) {
        outU = mid;
        return true;
      }
      return false;
    };

    constexpr int N = 256;
    std::vector<double> us(N + 1);
    std::vector<double> zs(N + 1, 0.0);
    std::vector<bool> ok(N + 1, false);
    double du = (static_cast<double>(uMax) - static_cast<double>(uMin)) / N;

    for (int i = 0; i <= N; ++i) {
      us[i] = static_cast<double>(uMin) + du * i;
      ok[i] = evalValid(us[i], zs[i]);
    }

    double bestAbs = -1.0;
    double bestU = 0.5 * (uMin + uMax);
    double bestZ = 0.0;
    double dMin = std::numeric_limits<double>::max();
    double dMax = std::numeric_limits<double>::lowest();

    auto consider = [&](double u, double z) {
      double az = std::abs(z);
      if (!res.found || az > bestAbs) {
        res.found = true;
        bestAbs = az;
        bestU = u;
        bestZ = z;
      }
    };

    int i = 0;
    while (i <= N) {
      if (!ok[i]) {
        ++i;
        continue;
      }
      int start = i;
      while (i <= N && ok[i]) ++i;
      int end = i - 1;

      double lu = us[start], lz = zs[start];
      if (start > 0) bisectBorder(us[start], us[start - 1], lu, lz);

      double ru = us[end], rz = zs[end];
      if (end < N) bisectBorder(us[end], us[end + 1], ru, rz);

      dMin = std::min(dMin, lu);
      dMax = std::max(dMax, ru);
      consider(lu, lz);
      consider(ru, rz);

      for (int k = start; k <= end; ++k) {
        consider(us[k], zs[k]);
        double leftU = (k > start) ? us[k - 1] : lu;
        double rightU = (k < end) ? us[k + 1] : ru;
        double leftAbs = (k > start) ? std::abs(zs[k - 1]) : std::abs(lz);
        double rightAbs = (k < end) ? std::abs(zs[k + 1]) : std::abs(rz);
        double curAbs = std::abs(zs[k]);

        if (curAbs >= leftAbs && curAbs >= rightAbs && rightU > leftU + 1e-9) {
          double optU = 0.0, optZ = 0.0;
          if (goldenMaxAbs(leftU, rightU, optU, optZ)) {
            consider(optU, optZ);
          }
        }
      }
    }

    if (res.found) {
      res.domMin = static_cast<float>(dMin);
      res.domMax = static_cast<float>(dMax);
      res.uBest = static_cast<float>(bestU);
      res.zBest = static_cast<float>(bestZ);
    }
    return res;
  };

  float xMin = bounds.mathMin.x, xMax = bounds.mathMax.x;
  float yMin = bounds.mathMin.y, yMax = bounds.mathMax.y;
  float zMin = std::min(0.0f, bounds.mathMin.z);
  float zMax = std::max(0.0f, bounds.mathMax.z);

  float rLo = std::min(slice.range[0], slice.range[1]);
  float rHi = std::max(slice.range[0], slice.range[1]);
  slice.currentPos = std::clamp(slice.currentPos, rLo, rHi);

  // 1. Жёлтые направляющие плоскости/линии на границах введённого диапазона [rLo, rHi]
  // 1. Жёлтые направляющие на 2D-проекциях через границы диапазона [rLo, rHi]
  const float yr = 1.0f, yg = 0.9f, yb = 0.1f;
  for (float val : {rLo, rHi}) {
    if (slice.axis == 0) {
      push3D(val, yMin, 0.0f, val, yMax, 0.0f, yr, yg, yb);
      push2D(2, val, yMin, val, yMax, yr, yg, yb);
      push2D(1, val, zMin, val, zMax, yr, yg, yb);
    } else if (slice.axis == 1) {
      push3D(xMin, val, 0.0f, xMax, val, 0.0f, yr, yg, yb);
      push2D(2, xMin, val, xMax, val, yr, yg, yb);
      push2D(0, val, zMin, val, zMax, yr, yg, yb);
    } else {
      push2D(1, xMin, val, xMax, val, yr, yg, yb);
      push2D(0, yMin, val, yMax, val, yr, yg, yb);
    }
  }

  // 2. Габариты жёлтого бруска и точка экстремума (px, py, pzTop)
  float x0 = xMin, x1 = xMax;
  float y0 = yMin, y1 = yMax;
  float px = slice.fixedX;
  float py = slice.fixedY;
  float pzTop = 0.0f;

if (slice.axis == 0) {
    px = slice.currentPos;
    Extremum1D ext = findExtremum1D(true, px, yMin, yMax);

    x0 = rLo;
    x1 = rHi;
    y0 = yMin;  // всегда полная ширина тела по побочной оси Y
    y1 = yMax;
    py = ext.uBest;
    pzTop = ext.found ? ext.zBest : 0.0f;
    slice.fixedX = px;
    slice.fixedY = py;

    push3D(px, py, 0.0f, px, py, pzTop, 0.2f, 0.9f, 1.0f);
    push2D(2, px, y0, px, y1, 0.2f, 0.9f, 1.0f);
    push2D(1, px, zMin, px, zMax, 0.2f, 0.9f, 1.0f);
  } else if (slice.axis == 1) {
    py = slice.currentPos;
    Extremum1D ext = findExtremum1D(false, py, xMin, xMax);

    y0 = rLo;
    y1 = rHi;
    x0 = xMin;  // всегда полная ширина тела по побочной оси X
    x1 = xMax;
    px = ext.uBest;
    pzTop = ext.found ? ext.zBest : 0.0f;
    slice.fixedX = px;
    slice.fixedY = py;

    push3D(px, py, 0.0f, px, py, pzTop, 0.2f, 0.9f, 1.0f);
    push2D(2, x0, py, x1, py, 0.2f, 0.9f, 1.0f);
    push2D(0, py, zMin, py, zMax, 0.2f, 0.9f, 1.0f);
  } else {
    // Случай Z оставляем прежним
    float half = slice.boxWidth * 0.5f;
    x0 = px - half;
    x1 = px + half;
    y0 = py - half;
    y1 = py + half;
    pzTop = slice.currentPos;
  }

  slice.evaluatedZ = pzTop;

  // 3. Строим жёлтый 3D-параллелепипед [x0, x1] x [y0, y1] x [z0, z1]
  float z0 = std::min(0.0f, pzTop);
  float z1 = std::max(0.0f, pzTop);

  push3D(x0, y0, z0, x1, y0, z0, yr, yg, yb);
  push3D(x1, y0, z0, x1, y1, z0, yr, yg, yb);
  push3D(x1, y1, z0, x0, y1, z0, yr, yg, yb);
  push3D(x0, y1, z0, x0, y0, z0, yr, yg, yb);

  push3D(x0, y0, z1, x1, y0, z1, yr, yg, yb);
  push3D(x1, y0, z1, x1, y1, z1, yr, yg, yb);
  push3D(x1, y1, z1, x0, y1, z1, yr, yg, yb);
  push3D(x0, y1, z1, x0, y0, z1, yr, yg, yb);

  push3D(x0, y0, z0, x0, y0, z1, yr, yg, yb);
  push3D(x1, y0, z0, x1, y0, z1, yr, yg, yb);
  push3D(x1, y1, z0, x1, y1, z1, yr, yg, yb);
  push3D(x0, y1, z0, x0, y1, z1, yr, yg, yb);

  // 4. Оранжевые кривые сечений z = f(x, y_экс) и z = f(x0, y) для правых 2D-графиков
  const int samples = 120;
  bool hasPrev = false;
  float prevU = 0.0f, prevV = 0.0f;
  for (int s = 0; s <= samples; ++s) {
    float sx = xMin + (xMax - xMin) * (static_cast<float>(s) / samples);
    double sz = surfaceParser.Evaluate(sx, py, 0.0);
    if (std::isfinite(sz) && areaParser.IsInside(sx, py, sz)) {
      float fz = static_cast<float>(sz);
      if (hasPrev) push2D(1, prevU, prevV, sx, fz, 1.0f, 0.45f, 0.25f);
      prevU = sx;
      prevV = fz;
      hasPrev = true;
    } else {
      hasPrev = false;
    }
  }

  hasPrev = false;
  for (int s = 0; s <= samples; ++s) {
    float sy = yMin + (yMax - yMin) * (static_cast<float>(s) / samples);
    double sz = surfaceParser.Evaluate(px, sy, 0.0);
    if (std::isfinite(sz) && areaParser.IsInside(px, sy, sz)) {
      float fz = static_cast<float>(sz);
      if (hasPrev) push2D(0, prevU, prevV, sy, fz, 1.0f, 0.45f, 0.25f);
      prevU = sy;
      prevV = fz;
      hasPrev = true;
    } else {
      hasPrev = false;
    }
  }

  // 5. Прямоугольники проекций параллелепипеда на все 3 плоскости (XY, XZ, YZ)
  pushRect2D(2, x0, x1, y0, y1, yr, yg, yb);  // XY
  pushRect2D(1, x0, x1, z0, z1, yr, yg, yb);  // XZ
  pushRect2D(0, y0, y1, z0, z1, yr, yg, yb);  // YZ

  return out;
}

void MeshBuilder::BuildSideProjection(int axis, std::vector<float>& outVerts) {
  outVerts.clear();
  if (surfacePoints.empty() || surfaceIndices.empty()) return;

  float uMin = (axis == 0) ? bounds.mathMin.x : bounds.mathMin.y;
  float uMax = (axis == 0) ? bounds.mathMax.x : bounds.mathMax.y;
  float span = uMax - uMin;
  if (span < 1e-6f) return;

  constexpr int numBins = 160;
  std::vector<float> minZ(numBins + 1, std::numeric_limits<float>::max());
  std::vector<float> maxZ(numBins + 1, std::numeric_limits<float>::lowest());
  std::vector<bool> valid(numBins + 1, false);

  float step = span / static_cast<float>(numBins);
  float invStep = static_cast<float>(numBins) / span;

  auto record = [&](int k, float z) {
    if (k < 0 || k > numBins) return;
    minZ[k] = std::min(minZ[k], z);
    maxZ[k] = std::max(maxZ[k], z);
    valid[k] = true;
  };

  auto rasterizeEdge = [&](const Point3D& a, const Point3D& b) {
    float u1 = static_cast<float>(axis == 0 ? a.x : a.y);
    float z1 = static_cast<float>(a.z);
    float u2 = static_cast<float>(axis == 0 ? b.x : b.y);
    float z2 = static_cast<float>(b.z);

    if (u1 > u2) {
      std::swap(u1, u2);
      std::swap(z1, z2);
    }

    float fStart = (u1 - uMin) * invStep;
    float fEnd = (u2 - uMin) * invStep;

    int kStart = std::max(0, static_cast<int>(std::ceil(fStart - 1e-5f)));
    int kEnd = std::min(numBins, static_cast<int>(std::floor(fEnd + 1e-5f)));

    float du = u2 - u1;
    if (kStart <= kEnd) {
      for (int k = kStart; k <= kEnd; ++k) {
        if (du > 1e-7f) {
          float uk = uMin + k * step;
          float t = std::clamp((uk - u1) / du, 0.0f, 1.0f);
          record(k, z1 + t * (z2 - z1));
        } else {
          record(k, z1);
          record(k, z2);
        }
      }
    } else {
      int kNear = std::clamp(static_cast<int>(std::round((fStart + fEnd) * 0.5f)), 0, numBins);
      record(kNear, z1);
      record(kNear, z2);
    }
  };

  // Проходим по всем треугольникам меша (поверхность, дно z=0 и стенки)
  for (size_t i = 0; i + 2 < surfaceIndices.size(); i += 3) {
    const Point3D& p0 = surfacePoints[surfaceIndices[i]];
    const Point3D& p1 = surfacePoints[surfaceIndices[i + 1]];
    const Point3D& p2 = surfacePoints[surfaceIndices[i + 2]];
    rasterizeEdge(p0, p1);
    rasterizeEdge(p1, p2);
    rasterizeEdge(p2, p0);
  }

  auto pushSeg = [&](float u1, float v1, float u2, float v2) {
    outVerts.insert(outVerts.end(), {u1, v1, 0.0f, r, g, b, u2, v2, 0.0f, r, g, b});
  };

  outVerts.reserve((numBins + 1) * 24);
  for (int k = 0; k <= numBins; ++k) {
    if (!valid[k]) continue;
    float uk = uMin + k * step;

    // Вертикальные замыкающие грани на левом и правом краях каждого куска проекции
    if (k == 0 || !valid[k - 1]) {
      pushSeg(uk, minZ[k], uk, maxZ[k]);
    }
    if (k == numBins || !valid[k + 1]) {
      pushSeg(uk, minZ[k], uk, maxZ[k]);
    }

    // Верхняя и нижняя огибающие
    if (k < numBins && valid[k + 1]) {
      float uNext = uMin + (k + 1) * step;
      pushSeg(uk, maxZ[k], uNext, maxZ[k + 1]);
      pushSeg(uk, minZ[k], uNext, minZ[k + 1]);
    }
  }
}

}  // namespace visual_integrator