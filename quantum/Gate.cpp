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

Gate Gate::CNOT(int totalQubits, int control, int target)
{
  int size = 1 << totalQubits;
  Gate g(size);

  for (int col = 0; col < size; col++)
  {
    int controlBit = (col >> (totalQubits - 1 - control)) & 1;

    int row = col;
    if (controlBit)
      row ^= (1 << (totalQubits - 1 - target)); // flip the target bit

    g.matrix[row][col] = 1;
  }

  return g;
}

Gate Gate::tensorProduct(const Gate& gate, int targetQubit, int totalQubits)
{
    int size = 1 << totalQubits;
    Gate result(size);

    for (int row = 0; row < size; row++)
    {
        for (int col = 0; col < size; col++)
        {
            // extract the bit at targetQubit position for row and col
            int rowBit = (row >> (totalQubits - 1 - targetQubit)) & 1;
            int colBit = (col >> (totalQubits - 1 - targetQubit)) & 1;

            // check all other bits match
            int rowOther = row & ~(1 << (totalQubits - 1 - targetQubit));
            int colOther = col & ~(1 << (totalQubits - 1 - targetQubit));

            if (rowOther == colOther)
                result.matrix[row][col] = gate.matrix[rowBit][colBit];
        }
    }
    return result;
}

Gate Gate::oracle(int target, int size)
{
  Gate g(size);
  for (int i = 0; i < size; i++)
  {
    if (i == target)
      g.matrix[i][i] = -1;
    else
      g.matrix[i][i] = 1;
  }
  return g;
}

Gate Gate::diffusion(int size)
{
  Gate g(size);
  double val = 2.0 / size;
  for (int i = 0; i < size; i++)
  {
    for (int j = 0; j < size; j++)
    {
      if (i == j)
        g.matrix[i][j] = val - 1.0;
      else
        g.matrix[i][j] = val;
    }
  }
  return g;
}

