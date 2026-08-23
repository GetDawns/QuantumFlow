#include "Gate.h"
#include <cmath>

Gate Gate::X()
{
  Gate g(2);
  g.matrix[0][0] = 0;
  g.matrix[0][1] = 1;
  g.matrix[1][0] = 1;
  g.matrix[1][1] = 0;
  return g;
}

Gate Gate::H()
{
  Gate h(2);
  double s = 1.0 / std::sqrt(2.0);
  h.matrix[0][0] = s;
  h.matrix[0][1] = s;
  h.matrix[1][0] = s;
  h.matrix[1][1] = -s;
  return h;
}

Gate Gate::Z()
{
  Gate z(2);
  z.matrix[0][0] = 1;
  z.matrix[0][1] = 0;
  z.matrix[1][0] = 0;
  z.matrix[1][1] = -1;
  return z;
}

Gate Gate::CNOT()
{
  Gate g(4);
  g.matrix[0][0] = 1;
  g.matrix[1][1] = 1;
  g.matrix[2][3] = 1;   
  g.matrix[3][2] = 1;
  return g;
}
Gate Gate::H_2qubit()
{
  double s = 1.0 / std::sqrt(2.0);
  Gate g(4);
  g.matrix[0][0] = s;
  g.matrix[0][2] = s;
  g.matrix[1][1] = s;
  g.matrix[1][3] = s;
  g.matrix[2][0] = s;
  g.matrix[2][2] = -s;
  g.matrix[3][1] = s;
  g.matrix[3][3] = -s;
  return g;
}
