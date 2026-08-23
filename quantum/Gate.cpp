#include "Gate.h"
#include <cmath>

Gate Gate::X()
{
  Gate g;
  g.matrix[0][0] = 0;
  g.matrix[0][1] = 1;
  g.matrix[1][0] = 1;
  g.matrix[1][1] = 0;
  return g;
}

Gate Gate::H()
{
  Gate h;
  double s = 1.0 / std::sqrt(2.0);
  h.matrix[0][0] = s;
  h.matrix[0][1] = s;
  h.matrix[1][0] = s;
  h.matrix[1][1] = -s;
  return h;
}

Gate Gate::Z()
{
  Gate z;
  z.matrix[0][0] = 1;
  z.matrix[0][1] = 0;
  z.matrix[1][0] = 0;
  z.matrix[1][1] = -1;
  return z;
}

