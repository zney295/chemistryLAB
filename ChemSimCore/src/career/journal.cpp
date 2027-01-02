#include "state/vessel_state.hpp"

using namespace std;
using namespace chem;
uint32_t chemsim_equation_groups(const char *equation) {
  if (!equation) return 0;
  const std::string_view eq(equation);
  // Match the stable archive notation, including pre-metadata profiles.
  auto arrow = eq.find(" -> ");
  size_t width = 4;
  if (arrow == eq.npos) { arrow = eq.find(" <=> "); width = 5; }
  if (arrow == eq.npos) { arrow = eq.find(" ⇌ "); width = string_view(" ⇌ ").size(); }
  if (arrow == eq.npos) { arrow = eq.find(" → "); width = string_view(" → ").size(); }
  if (arrow == eq.npos) return CHEM_OTHER;
  const auto lhs = eq.substr(0, arrow), rhs = eq.substr(arrow + width);
  uint32_t groups = 0;
  if (rhs.find("(s)")!=rhs.npos || rhs.starts_with("Al(OH)3 +") || rhs.starts_with("Zn(OH)2 +"))
    groups |= CHEM_PRECIPITATION;
  if (lhs.starts_with("MnO4-") || lhs.starts_with("Cr2O7") || lhs.starts_with("ClO-") || lhs.starts_with("2NO2-") ||
      lhs.starts_with("I2 + 2S2O3") || lhs.starts_with("Mg +") || lhs.starts_with("Fe +") ||
      lhs.starts_with("2Al +") || lhs.starts_with("2MnO4-") || lhs.starts_with("Cu + ") || lhs.starts_with("3Cu + ") ||
      lhs.starts_with("Zn + ") || lhs.starts_with("2H2O2") || lhs.starts_with("2Na + ") ||
      lhs.starts_with("2K + ") || lhs.find("2Ag+ + 3NH3") != lhs.npos)
    groups |= CHEM_REDOX;
  if (!(groups & CHEM_REDOX) && !(groups & CHEM_PRECIPITATION) &&
      (lhs.find("H+") != lhs.npos || lhs.ends_with("OH-") || lhs.starts_with("CaO + ")))
    groups |= CHEM_ACID_BASE;
  // Match whole products after any coefficient. CaCl2, NO2- and H2O2
  // must not masquerade as gases.
  for (auto rest = rhs; !rest.empty();) {
    const auto end = rest.find(" + ");
    auto token = rest.substr(0,end);
    while (!token.empty() && token.front()>='0' && token.front()<='9') token.remove_prefix(1);
    token = token.substr(0,token.find(' '));
    if (token.ends_with("(g)") || token == "H2" || token == "CO2" || token == "O2" ||
        token == "H2S" || token == "Cl2" || token == "NO" || token == "NO2" || token == "SO2") {
      groups |= CHEM_GAS_FORMATION;
      break;
    }
    if (end == rest.npos) break;
    rest.remove_prefix(end+3);
  }
  return groups ? groups : static_cast<uint32_t>(CHEM_OTHER);
}
