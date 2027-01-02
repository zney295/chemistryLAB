#include "solvers/acid_base.hpp"
#include <cmath>

using namespace std;
namespace chem {
double kw(double temp) {
  return 1e-14 *
         exp(6710 * (1 / 298.15 - 1 / (clamp(temp, 0., 150.) + 273.15)));
}
Balance balance(const Vessel &v, double h) {
  Balance b;
  b.ion(h, 1);
  b.ion(kw(v.temp) / h, -1);
  for (auto [id, n] : v.mol) {
    double c = n / v.aqueous;
    if (id == "Li" || id == "Na" || id == "K")
      b.ion(c, 1);
    else if (id == "Cu" || id == "Fe2" || id == "Ni" || id == "Co" || id == "Ag") {
      // First aquo-ion hydrolysis M^z + H2O <=> MOH^(z-1) + H+.
      // MINTEQ v4 log K at 25 C, rounded for the ideal-activity solver.
      // Split only for charge and ionic strength, preserving analytical totals.
      const double ka = id == "Cu" ? 3.184e-8 : id == "Fe2" ? 4.009e-10 :
                        id == "Ni" ? 1.268e-10 : id == "Co" ? 2.009e-10 : 1.007e-12;
      const int z = id == "Ag" ? 1 : 2;
      const double hydrolysed = c * ka / (h + ka);
      b.ion(c - hydrolysed, z);
      b.ion(hydrolysed, z - 1);
    } else if (id == "Sr" || id == "Ca" || id == "Ba" || id == "Zn" ||
             id == "Mn" || id == "Pb" || id == "ammine" || id == "Mg" ||
             id == "Cd" || id == "FeSCN" || id == "violet" || id=="FeSal")
      b.ion(c, 2);
    else if (id == "Al" || id == "Cr")
      b.ion(c, 3);
    else if (id == "Cl" || id == "Br" || id == "I" || id == "NO3" ||
             id == "MnO4" || id == "aluminate" || id == "gluconate" || id == "SCN")
      b.ion(c, -1);
    else if (id == "ferrocyanide") b.ion(c, -4);
    else if (id == "ClO" || id == "nitrite" || id == "phenol" || id == "salicylic") {
      const double ka = id=="ClO" ? 2.95e-8 : id=="nitrite" ? 5.01e-4 : id=="phenol" ? 1.12e-10 : .00107;
      b.ion(c * ka / (h+ka), -1);
    } else if (id=="oxalic" || id=="citric" || id=="sulfite") {
      const bool cit = id=="citric", ox = id=="oxalic";
      double a = (cit ? 7.41e-4 : ox ? .05623 : .01549)/h;
      double d = a*(cit ? 1.738e-5 : ox ? 5.37e-5 : 6.31e-8)/h;
      double e = cit ? d*3.98e-7/h : 0;
      double f = c/(1+a+d+e);
      b.ion(f*a,-1); b.ion(f*d,-2); b.ion(f*e,-3);
    } else if (id == "zincate" || id=="dichromate" || id=="thio" || id=="tetrathionate" || id=="CoCl4")
      b.ion(c, -2);
    else if (id == "Ac")
      b.ion(c * 1.7378e-5 / (h + 1.7378e-5), -1);
    else if (id == "N")
      b.ion(c * h / (h + 5.6234e-10), 1);
    else if (id == "Fe3") {
      double a = c * h / (h + .00631);
      b.ion(a, 3);
      b.ion(c - a, 2);
    } else if (id == "SO4") {
      double a = c * h / (h + .012);
      b.ion(a, -1);
      b.ion(c - a, -2);
    } else if (id == "C" || id == "S" || id == "P") {
      double a = (id == "C" ? 4.467e-7 : id == "P" ? .00711 : 1e-7) / h;
      double d = a * (id == "C" ? 4.677e-11 : id == "P" ? 6.32e-8 : 1e-14) / h;
      double e = id == "P" ? d * 4.5e-13 / h : 0;
      double f = c / (1 + a + d + e);
      b.ion(f * a, -1);
      b.ion(f * d, -2);
      b.ion(f * e, -3);
    }
  }
  return b;
}
double hydrogen(const Vessel &v) {
  double lo = 1e-15, hi = 20;
  for (int i = 0; i < 64; ++i) {
    double mid = sqrt(lo * hi);
    if (balance(v, mid).charge < 0)
      lo = mid;
    else
      hi = mid;
  }
  return sqrt(lo * hi);
}
} // namespace chem
