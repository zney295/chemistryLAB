#include "catalog/species_registry.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace {
// Integer formula grammar with bounded nesting. A polymer formula denotes
// one repeat unit. Phase annotations and ionic charge live in separate fields.
class FormulaParser {
  std::string_view s;
  size_t pos = 0;
  int multiplier() {
    if (pos == s.size() || s[pos] < '0' || s[pos] > '9') return 1;
    int n = 0;
    while (pos < s.size() && s[pos] >= '0' && s[pos] <= '9') {
      n = 10*n + (s[pos++] - '0');
      if (n > 10000) throw std::invalid_argument("atom count out of range");
    }
    if (!n) throw std::invalid_argument("zero atom multiplier");
    return n;
  }
  Elements group(char close, int depth) {
    if (depth > 16) throw std::invalid_argument("formula nesting");
    Elements result;
    while (pos < s.size() && s[pos] != close) {
      const char ch = s[pos++];
      Elements part;
      if (ch == '(' || ch == '[') {
        part = group(ch=='(' ? ')' : ']', depth+1);
      } else if (ch >= 'A' && ch <= 'Z') {
        std::string symbol(1, ch);
        if (pos < s.size() && s[pos]>='a' && s[pos]<='z') symbol += s[pos++];
        part[symbol] = 1;
      } else throw std::invalid_argument("invalid formula " + std::string(s));
      const int count = multiplier();
      for (const auto& [atom, number] : part) {
        auto& total = result[atom];
        if (number > (1000000-total)/count) throw std::invalid_argument("atom overflow");
        total += number*count;
      }
    }
    if (result.empty() || (close && pos==s.size())) throw std::invalid_argument("incomplete formula");
    if (close) ++pos;
    return result;
  }
public:
  explicit FormulaParser(std::string_view text): s(text) {}
  Elements parse() { return group(0,0); }
};
}
Elements SpeciesRegistry::elements(std::string_view formula) {
  if (formula=="(C6H10O5)n") formula="C6H10O5";
  return FormulaParser(formula).parse();
}
void FormulaBalance::add(const Species& species, double amount) {
  charge += species.charge * amount;
  for (const auto& [atom,count] : species.atoms) atoms[atom] += amount * count;
}
bool FormulaBalance::balanced(double tol) const {
  return std::abs(charge)<tol && std::all_of(atoms.begin(),atoms.end(),
      [tol](const auto& p){ return std::abs(p.second)<tol; });
}

SpeciesId SpeciesRegistry::append(Species definition, const std::vector<std::string>& aliases) {
  if (rows.size() >= no_species) throw std::length_error("species registry full");
  const auto id = static_cast<SpeciesId>(rows.size());
  auto assign = [&](const std::string& alias) {
    if (alias.empty() || !ids.emplace(alias,id).second)
      throw std::invalid_argument("invalid or duplicate species name: "+alias);
  };
  assign(definition.name);
  for (const auto& alias : aliases) assign(alias);
  rows.push_back(std::move(definition));
  return id;
}
SpeciesId SpeciesRegistry::require(std::string_view name) const {
  const auto id = find(name);
  if (id == no_species) throw std::invalid_argument("unknown species: "+std::string(name));
  return id;
}
void SpeciesRegistry::validate(std::string_view name, std::span<const Component> terms,
                               int consumed_electrons) const {
  FormulaBalance sum;
  sum.charge = consumed_electrons; // -n electrons on left contribute +n
  bool product = false, reactant = false;
  for (auto [id,k] : terms) {
    if (k == 0 || k < -10000 || k > 10000) throw std::invalid_argument("invalid coefficient");
    reactant |= k < 0;
    // Removing a negative proton marker is a product in the underlying
    // component balance (e.g. HA formed by H+ and a deprotonated site).
    const auto &sp = rows.at(id);
    product |= k > 0 || (k < 0 && sp.phase == Phase::marker && sp.charge < 0);
    sum.add(rows.at(id), k);
  }
  if (!product || !reactant || !sum.balanced())
    throw std::invalid_argument("unbalanced atoms or charge: " + std::string(name));
}
