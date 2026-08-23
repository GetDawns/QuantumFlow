#pragma once

#include <complex>

struct Gate
{
  std::complex<double> matrix[2][2];
  static Gate X();
  static Gate H();
  static Gate Z(); 
};



