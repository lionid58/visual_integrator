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

}  // namespace visual_integrator