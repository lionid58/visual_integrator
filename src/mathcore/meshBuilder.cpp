#include "visual_integrator/mathcore/meshBuilder.h"

namespace visual_integrator {

int MeshBuilder::SetSurface(const std::string& strFunc)
{
    surfaceParser.ParseFunc(strFunc);
    return 0;
}
int MeshBuilder::SetArea(const std::string& rawText) {
    areaParser.ParseArea(rawText);
    return 0;
}
void MeshBuilder::GetCoordSteps() 
{
  stepX = (x_max - x_min) / countCells;
  stepY = (y_max - y_min) / countCells;
}

void MeshBuilder::InitMesh()
{
  surfacePoints.clear();
  int nodesCount = countCells + 1;
  mesh.assign(nodesCount, std::vector<int>(nodesCount, -1));

  int nextVertexId = 0;
  GetCoordSteps();

  for (int i = 0; i < nodesCount; i++) {
    double x = x_min + stepX * i;
    for (int j = 0; j < nodesCount; j++) 
    {
        double y = y_min + stepY * j;
        double z = surfaceParser.Evaluate(x, y, 0);
        if (std::isfinite(z) && areaParser.IsInside(x, y, z))
        {
            mesh[i][j] = nextVertexId++;
            surfacePoints.push_back(Point3D(x,y ,z));
        }
    }
  }
}

void MeshBuilder::TriangulateSurface()
{
  surfaceIndices.clear();
  /*
     (j)
      ↑
      |
      |
      0---> (i)


      i_j1 (i, j+1) ----- i1_j1 (i+1, j+1)
      |                    |
  ij (i, j)   -----  i1_j (i+1, j)
  */
  unsigned int poly[6];
  int polySize = 0;

  for (int i = 0; i < countCells; i++) 
  {
    for (int j = 0; j < countCells; j++) 
    {
      int id[4] = {mesh[i][j], mesh[i + 1][j], mesh[i + 1][j + 1], mesh[i][j + 1]};
      // весь квадрат вне области
      if (id[0] == -1 && id[1] == -1 && id[2] == -1 && id[3] == -1) continue;

      // отчищаем массив poly
      for (int tmp_i = 0; tmp_i < 6; tmp_i++) poly[tmp_i] = 0;
      polySize = 0;
      Point2D coord[4] = {GetNodeCoord(i, j), GetNodeCoord(i + 1, j), 
          GetNodeCoord(i + 1, j + 1), GetNodeCoord(i, j + 1)
      };

      for (int k = 0; k < 4; k++)
      {
        int next = (k + 1) % 4;

        // если уго нутри добавим его
        if (id[k] != -1)
        {
          poly[polySize++] = static_cast<unsigned int>(id[k]);
        }

        // если один из концов внтри, а другой снаружи
        if ((id[k] != -1) != (id[next] != -1))
        {
          Point3D borderPt = (id[k] != -1) ? 
              dichotomy(coord[k], coord[next]):
              dichotomy(coord[next], coord[k]);

          unsigned int newId = static_cast<unsigned int>(surfacePoints.size());
          surfacePoints.push_back(borderPt);
          poly[polySize++] = newId;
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
        } else {
          surfaceIndices.push_back(poly[0]);
          surfaceIndices.push_back(poly[1]);
          surfaceIndices.push_back(poly[2]);

          surfaceIndices.push_back(poly[3]);
          surfaceIndices.push_back(poly[4]);
          surfaceIndices.push_back(poly[5]);
        }
      } else {
        // Все остальные случаи (3, 4 или 5 вершин — включая полный квадрат!)
        // Разбиваем «веером» от poly[0]
        for (int t = 1; t < polySize - 1; ++t) {
          surfaceIndices.push_back(poly[0]);
          surfaceIndices.push_back(poly[t]);
          surfaceIndices.push_back(poly[t + 1]);
        }
      }

    }
  }
}

Point3D MeshBuilder::dichotomy(Point2D inside, Point2D outside)
{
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

Point2D MeshBuilder::GetNodeCoord(int i, int j) const
{
  return Point2D(x_min + stepX * i, y_min + stepY * j);
}

void MeshBuilder::Build()
{
  InitMesh();
  TriangulateSurface();
  PackVertices();
}

void MeshBuilder::PackVertices() {
  renderVertices.clear();
  renderVertices.reserve(surfacePoints.size() * 6);

  for (const auto& pt : surfacePoints) {
    //OpenGL (x, z, -y)
    renderVertices.push_back(static_cast<float>(pt.x));
    renderVertices.push_back(static_cast<float>(pt.z));
    renderVertices.push_back(static_cast<float>(-pt.y));

    renderVertices.push_back(r);
    renderVertices.push_back(g);
    renderVertices.push_back(b);
  }
}

}  // namespace visual_integrator