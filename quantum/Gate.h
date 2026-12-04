#pragma once
#include <array>
#include <cmath>
#include <complex>
#include <cstdio>
#include <numbers>
#include <string>

using cd = std::complex<double>;

// 2x2 operator, row-major: { m00, m01, m10, m11 }
using Mat2 = std::array<cd, 4>;

namespace gates
{
inline const double kInvSqrt2 = 1.0 / std::sqrt(2.0);

inline Mat2 I() { return { 1, 0, 0, 1 }; }
inline Mat2 X() { return { 0, 1, 1, 0 }; }
inline Mat2 Y() { return { 0, cd(0, -1), cd(0, 1), 0 }; }
inline Mat2 Z() { return { 1, 0, 0, -1 }; }
inline Mat2 H() { return { kInvSqrt2, kInvSqrt2, kInvSqrt2, -kInvSqrt2 }; }
inline Mat2 Phase(double theta) { return { 1, 0, 0, std::polar(1.0, theta) }; }
inline Mat2 S() { return Phase(std::numbers::pi / 2); }
inline Mat2 Sdg() { return Phase(-std::numbers::pi / 2); }
inline Mat2 T() { return Phase(std::numbers::pi / 4); }
inline Mat2 Tdg() { return Phase(-std::numbers::pi / 4); }

inline Mat2 Rx(double theta)
{
    double c = std::cos(theta / 2), s = std::sin(theta / 2);
    return { c, cd(0, -s), cd(0, -s), c };
}

inline Mat2 Ry(double theta)
{
    double c = std::cos(theta / 2), s = std::sin(theta / 2);
    return { c, -s, s, c };
}

inline Mat2 Rz(double theta)
{
    return { std::polar(1.0, -theta / 2), 0, 0, std::polar(1.0, theta / 2) };
}

// "π/4", "-3π/2", "0" ... falls back to radians when no small fraction of π fits
inline std::string angleLabel(double theta)
{
    const double ratio = theta / std::numbers::pi;
    for (int den = 1; den <= 16; ++den)
    {
        const double num = ratio * den;
        const long rounded = std::lround(num);
        if (std::abs(num - double(rounded)) > 1e-9)
            continue;
        if (rounded == 0)
            return "0";
        std::string s = rounded == 1 ? "" : rounded == -1 ? "-" : std::to_string(rounded);
        s += "\xCF\x80"; // π
        if (den != 1)
            s += "/" + std::to_string(den);
        return s;
    }
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.2f", theta);
    return buf;
}
}
