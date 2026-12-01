#pragma once

#include <algorithm>
#include <glm/vec3.hpp>
#include <limits>
#include <utility>
#include <vector>

#include "visual_integrator/mathcore/Points.h"
#include "visual_integrator/mathcore/areaParser.h"
#include "visual_integrator/mathcore/meshParameters.h"
#include "visual_integrator/mathcore/parser.h"
#include "visual_integrator/rendering/meshbounds.h"
#include "visual_integrator/ui/SliceSettings.h"

namespace visual_integrator {

class MeshBuilder {
 public:
  MeshBuilder() = default;
  ~MeshBuilder() = default;

  void SetMeshParams(MeshParameters* meshParams);
  int SetSurface(const std::string& strFunc);
  int SetArea(const std::string& strFunc);
  void SetMeshParams(MeshParameters* meshParams);
  int SetSurface(const std::string& strFunc);
  int SetArea(const std::string& strFunc);

  // Эта функция будет создавать массив точкек секти,
  // в процесс чего проверять принадлежность точки к области
  void InitMesh();
  void Build();
  const std::vector<float>& GetVertices() const { return renderVertices; }
  const std::vector<unsigned int>& GetIndices() const { return surfaceIndices; }

  // чтобы в режиме просмотра нельзя было оказаться внутри фигуры
  const MeshBounds& GetBounds() const { return bounds; }

  const std::vector<float>& GetProjXYVertices() const { return projXYVertices; }
  const std::vector<float>& GetProjXYVertices() const { return projXYVertices; }

 private:
  MeshParameters* localMeshParams = nullptr;
  ParserFunc surfaceParser;
  AreaParser areaParser;
  // 3Д сечение
  SliceRenderData BuildSliceData(SliceSettings& slice);

 private:
  MeshParameters* localMeshParams = nullptr;
  ParserFunc surfaceParser;
  AreaParser areaParser;

  // оформление
  float r = 228.0 / 255.0, g = 93.0 / 255.0, b = 89.0 / 255.0;

  // начальная сетка
  double x_min = -5, x_max = 5;
  double y_min = -5, y_max = 5;
  double stepX = 0, stepY = 0;
  void GetCoordSteps();
  Point2D GetNodeCoord(int i, int j) const;

  // mesh содержит номера только подходящих звеньев 0, 1, 2...
  // если номер не подходит, то на этом месте стоит -1
  std::vector<std::vector<int>> mesh;
  // точки поверхности
  std::vector<Point3D> surfacePoints;
  // треугольникеи построенные по точкам поверхности
  std::vector<unsigned int> surfaceIndices;
  // массив содержащий нормали к точкам
  std::vector<glm::vec3> pointsNormals;
  // массив содержащий точки и цвет и нормали
  std::vector<float> renderVertices;
  // массив границ
  std::vector<std::pair<unsigned int, unsigned int>> borderEdges;

  // достраиваем точки лежащие на рёбрах сетки
  void TriangulateSurface();
  void BuildBottomAndWalls();
  Point3D dichotomy(Point2D inside, Point2D outside);
  void PackVertices();
  MeshBounds bounds;
  // достраиваем точки лежащие на рёбрах сетки
  void TriangulateSurface();
  void BuildBottomAndWalls();
  void ComputeNormals();
  Point3D dichotomy(Point2D inside, Point2D outside);
  void PackVertices();
  MeshBounds bounds;

  // 2D проекции
  std::vector<float> projXYVertices;
  // 2D проекции
  std::vector<float> projXYVertices;

  std::vector<float> projXZVertices;
  std::vector<float> projYZVertices;
  void BuildSideProjection(int axis, std::vector<float>& outVerts);
};

}  // namespace visual_integrator