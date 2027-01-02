#include "organic/mol_graph.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cctype>
#include <map>
#include <numeric>
#include <set>
#include <stdexcept>
#include <tuple>

using namespace std;
namespace chem::organic {
namespace {
constexpr string_view elements[] = {
    "*",  "H",  "He", "Li", "Be", "B",  "C",  "N",  "O",  "F",  "Ne", "Na", "Mg", "Al", "Si", "P",  "S",
    "Cl", "Ar", "K",  "Ca", "Sc", "Ti", "V",  "Cr", "Mn", "Fe", "Co", "Ni", "Cu", "Zn", "Ga", "Ge", "As",
    "Se", "Br", "Kr", "Rb", "Sr", "Y",  "Zr", "Nb", "Mo", "Tc", "Ru", "Rh", "Pd", "Ag", "Cd", "In", "Sn",
    "Sb", "Te", "I",  "Xe", "Cs", "Ba", "La", "Ce", "Pr", "Nd", "Pm", "Sm", "Eu", "Gd", "Tb", "Dy", "Ho",
    "Er", "Tm", "Yb", "Lu", "Hf", "Ta", "W",  "Re", "Os", "Ir", "Pt", "Au", "Hg", "Tl", "Pb", "Bi", "Po",
    "At", "Rn", "Fr", "Ra", "Ac", "Th", "Pa", "U",  "Np", "Pu", "Am", "Cm", "Bk", "Cf", "Es", "Fm", "Md",
    "No", "Lr", "Rf", "Db", "Sg", "Bh", "Hs", "Mt", "Ds", "Rg", "Cn", "Nh", "Fl", "Mc", "Lv", "Ts", "Og"};
constexpr uint64_t bit(int i) {
  return uint64_t{1} << i;
}
int atomicNumber(string_view name) {
  auto it = find(begin(elements), end(elements), name);
  if (it == end(elements))
    throw invalid_argument("unknown element");
  return int(it - begin(elements));
}
bool halogen(int z) {
  return z == 9 || z == 17 || z == 35 || z == 53;
}
bool organicSubset(int z) {
  return (z >= 5 && z <= 9) || z == 15 || z == 16 || halogen(z) || z == 0;
}
bool aromaticElement(int z) {
  return (z >= 5 && z <= 8) || z == 15 || z == 16 || z == 33 || z == 34;
}
int multiplicity(int order) {
  return order == aromatic ? 1 : order == quadruple ? 4 : order;
}
void requireAtom(const MolGraph &g, int i) {
  if (i < 0 || i >= g.count)
    throw invalid_argument("bad atom index");
}
int valence(const Atom &a, int used) {
  switch (a.z) {
  case 1:
    return 1;
  case 5:
    return 3 - a.charge;
  case 6:
    return 4 - abs(a.charge);
  case 7:
    return 3 + a.charge;
  case 8:
    return 2 + a.charge;
  case 14:
    return 4;
  case 15:
    return used > 3 ? 5 : 3;
  case 16:
    return used > 4 ? 6 : used > 2 ? 4 : 2;
  default:
    return halogen(a.z) ? 1 + a.charge : used;
  }
}
void hydrogens(MolGraph &g) {
  for (int i = 0; i < g.count; ++i) {
    auto &a = g.atoms[i];
    int used = 0, delocalized = 0;
    for (int j = 0; j < a.degree; ++j) {
      const int order = g.bonds[a.edges[j]].order;
      used += multiplicity(order);
      delocalized += order == aromatic;
    }
    if (delocalized && (a.z == 6 || a.z == 5 || (a.z == 7 && !a.hydrogens && a.degree < 3)) &&
        a.charge == 0 && used == a.degree)
      ++used;
    const int target = valence(a, used);
    if (!a.bracket)
      a.hydrogens = uint8_t(max(0, target - used));
    if ((a.z == 6 || a.z == 7 || a.z == 8 || a.z == 1 || a.z == 9) && used + a.hydrogens > target)
      throw invalid_argument("SMILES valence");
    if (a.parity && (a.degree + a.hydrogens != 4 || a.hydrogens > 1))
      throw invalid_argument("invalid tetrahedral valence");
  }
}
void addEdge(Atom &a, int e) {
  if (a.degree >= max_neighbors)
    throw length_error("atom degree");
  a.edges[a.degree++] = uint8_t(e);
}
} // namespace
string_view symbol(int z) {
  if (z < 0 || z >= int(size(elements)))
    throw invalid_argument("element index");
  return elements[z];
}
int MolGraph::other(int e, int i) const {
  if (e < 0 || e >= edges)
    throw invalid_argument("bad edge");
  const auto &b = bonds[e];
  if (b.a == i)
    return b.b;
  if (b.b == i)
    return b.a;
  throw invalid_argument("edge is not incident");
}
int MolGraph::neighbor(int i, int j) const {
  requireAtom(*this, i);
  if (j < 0 || j >= atoms[i].degree)
    throw invalid_argument("bad neighbor");
  return other(atoms[i].edges[j], i);
}
int MolGraph::edge(int a, int b) const {
  requireAtom(*this, a);
  for (int i = 0; i < atoms[a].degree; ++i)
    if (neighbor(a, i) == b)
      return atoms[a].edges[i];
  return none;
}
int MolGraph::add(int z, int charge) {
  if (count >= max_atoms)
    throw length_error("SMILES atom limit");
  if (z < 0 || z >= int(size(elements)) || abs(charge) > 15)
    throw invalid_argument("atom");
  Atom &a = atoms[count];
  a = {};
  a.z = uint8_t(z);
  a.charge = int8_t(charge);
  a.bracket = !organicSubset(z) || charge != 0;
  return count++;
}
int MolGraph::connect(int a, int b, int order, int direction) {
  requireAtom(*this, a);
  requireAtom(*this, b);
  if (edges >= max_bonds || a == b || edge(a, b) != none || order < 1 || order > quadruple ||
      abs(direction) > 1 || atoms[a].degree == max_neighbors || atoms[b].degree == max_neighbors)
    throw invalid_argument("bond");
  const int i = edges++;
  bonds[i] = {uint8_t(a), uint8_t(b), uint8_t(order), int8_t(direction), false};
  addEdge(atoms[a], i);
  addEdge(atoms[b], i);
  return i;
}
void MolGraph::disconnect(int a, int b) {
  const int id = edge(a, b);
  if (id == none)
    throw invalid_argument("missing bond");
  for (int i = 0; i < count; ++i) {
    auto &atom = atoms[i];
    int n = 0;
    for (int j = 0; j < atom.degree; ++j) {
      const int k = atom.edges[j];
      if (k != id)
        atom.edges[n++] = uint8_t(k - (k > id));
    }
    atom.degree = uint8_t(n);
  }
  for (int i = id + 1; i < edges; ++i)
    bonds[i - 1] = bonds[i];
  --edges;
}
void MolGraph::setOrder(int a, int b, int order) {
  const int e = edge(a, b);
  if (e == none || order < 1 || order > quadruple)
    throw invalid_argument("bond order");
  bonds[e].order = uint8_t(order);
  bonds[e].direction = 0;
}
void MolGraph::substitute(int center, int previous, int next) {
  // Replace an incident edge in place so an SN2 parity change is exactly
  // one sign flip, independent of the index of the leaving group.
  requireAtom(*this, next);
  const int e = edge(center, previous);
  if (e == none || edge(center, next) != none || next == center || atoms[next].degree >= max_neighbors)
    throw invalid_argument("substitution");
  auto &old = atoms[previous];
  auto *last = remove(old.edges, old.edges + old.degree, uint8_t(e));
  old.degree = uint8_t(last - old.edges);
  addEdge(atoms[next], e);
  bonds[e] = {uint8_t(center), uint8_t(next), single, 0, false};
}
int MolGraph::append(const MolGraph &g) {
  if (count + g.count > max_atoms || edges + g.edges > max_bonds)
    throw length_error("product size");
  const int offset = count;
  for (int i = 0; i < g.count; ++i) {
    Atom a = g.atoms[i];
    for (int j = 0; j < a.degree; ++j)
      a.edges[j] += uint8_t(edges);
    atoms[count++] = a;
  }
  for (int i = 0; i < g.edges; ++i) {
    Bond b = g.bonds[i];
    b.a += uint8_t(offset);
    b.b += uint8_t(offset);
    bonds[edges++] = b;
  }
  return offset;
}
uint64_t MolGraph::fragment(int start, int exclude) const {
  requireAtom(*this, start);
  uint64_t seen = 0, todo = bit(start);
  while (todo) {
    int i = countr_zero(todo);
    todo &= todo - 1;
    if (i == exclude || (seen & bit(i)))
      continue;
    seen |= bit(i);
    for (int j = 0; j < atoms[i].degree; ++j)
      todo |= bit(neighbor(i, j)) & ~seen;
  }
  return seen;
}
MolGraph MolGraph::subset(uint64_t keep) const {
  MolGraph g{};
  int index[max_atoms]{}, remap[max_bonds]{};
  for (int i = 0; i < count; ++i)
    if (keep & bit(i)) {
      index[i] = g.count;
      g.atoms[g.count++] = atoms[i];
    }
  for (int i = 0; i < edges; ++i) {
    auto b = bonds[i];
    remap[i] = none;
    if (!(keep & bit(b.a)) || !(keep & bit(b.b)))
      continue;
    b.a = uint8_t(index[b.a]);
    b.b = uint8_t(index[b.b]);
    remap[i] = g.edges;
    g.bonds[g.edges++] = b;
  }
  for (int i = 0; i < g.count; ++i) {
    auto &a = g.atoms[i];
    int n = 0;
    for (int j = 0; j < a.degree; ++j)
      if (remap[a.edges[j]] != none)
        a.edges[n++] = uint8_t(remap[a.edges[j]]);
    a.degree = uint8_t(n);
  }
  return g;
}
namespace {
class Parser {
  string_view s;
  size_t p = 0;
  MolGraph g{};
  struct Mark {
    int atom = none, order = 0, dir = 0, slot = 0;
  };
  array<Mark, 100> marks{};
  struct Branch {
    int origin, count;
  };
  vector<Branch> branches;
  int current = none, order = 0, dir = 0;
  bool require_next = true;
  char peek(size_t offset = 0) const { return p + offset < s.size() ? s[p + offset] : '\0'; }
  bool consume(char ch) {
    if (peek() != ch)
      return false;
    ++p;
    return true;
  }
  static bool digit(char c) { return c >= '0' && c <= '9'; }
  int number(int limit, int max_digits) {
    int n = 0, d = 0;
    if (!digit(peek()))
      throw invalid_argument("expected digits");
    while (digit(peek())) {
      n = 10 * n + (s[p++] - '0');
      if (n > limit || ++d > max_digits)
        throw invalid_argument("SMILES number");
    }
    return n;
  }
  int atom() {
    const bool bracket = consume('[');
    const int mass = bracket && digit(peek()) ? number(999, 3) : 0;
    char ch = peek();
    const bool lower = ch >= 'a' && ch <= 'z';
    if (!(lower || (ch >= 'A' && ch <= 'Z') || ch == '*'))
      throw invalid_argument("expected atom");
    ++p;
    string name(1, char(toupper(static_cast<unsigned char>(ch))));
    if (peek() >= 'a' && peek() <= 'z' &&
        (bracket || (ch == 'C' && peek() == 'l') || (ch == 'B' && peek() == 'r')))
      name += s[p++];
    const int z = atomicNumber(name);
    if ((!bracket && !organicSubset(z)) || (lower && !aromaticElement(z)))
      throw invalid_argument("SMILES element");
    const int i = g.add(z);
    auto &a = g.atoms[i];
    a.bracket = bracket;
    a.isotope = uint16_t(mass);
    a.aromatic = lower;
    if (bracket) {
      if (consume('@')) {
        a.parity = consume('@') ? 1 : -1;
        if (peek() == 'T' && peek(1) == 'H') {
          p += 2;
          if (consume('2'))
            a.parity = 1;
          else if (!consume('1'))
            throw invalid_argument("tetrahedral descriptor");
        }
      }
      if (consume('H'))
        a.hydrogens = uint8_t(digit(peek()) ? number(9, 1) : 1);
      if (peek() == '+' || peek() == '-') {
        const char sign = s[p++];
        const int magnitude = consume(sign) ? 2 : digit(peek()) ? number(15, 2) : 1;
        a.charge = int8_t(sign == '-' ? -magnitude : magnitude);
      }
      if (consume(':'))
        a.atom_class = uint16_t(number(65535, 5));
      if (!consume(']'))
        throw invalid_argument("unclosed or unsupported bracket atom");
      if (current == none && a.hydrogens == 1)
        a.parity = int8_t(-a.parity);
    }
    return i;
  }
  int inferred(int i, int j) const { return g.atoms[i].aromatic && g.atoms[j].aromatic ? aromatic : single; }
  void ring() {
    if (current == none || require_next)
      throw invalid_argument("unexpected ring");
    int index = 0;
    if (consume('%')) {
      if (!digit(peek()) || !digit(peek(1)))
        throw invalid_argument("short percent ring");
      index = 10 * (peek() - '0') + peek(1) - '0';
      p += 2;
    } else
      index = s[p++] - '0';
    auto &mark = marks[index];
    if (mark.atom == none) {
      mark = {current, order, dir, int(g.atoms[current].degree)};
      // Reserve a spot in encounter order without installing a dangling
      // edge. A later opening on the same atom follows earlier openings.
      for (int j = 0; j < 100; ++j)
        if (j != index && marks[j].atom == current)
          ++mark.slot;
    } else {
      if ((mark.order && order && order != mark.order) || (dir && mark.dir && mark.dir != -dir))
        throw invalid_argument("conflicting ring bonds");
      const int type = order ? order : mark.order ? mark.order : inferred(mark.atom, current);
      const int e = g.connect(mark.atom, current, type, mark.dir ? mark.dir : -dir);
      auto &a = g.atoms[mark.atom];
      int slot = mark.slot;
      for (int j = 0; j < 100; ++j)
        if (marks[j].atom == mark.atom && marks[j].slot < mark.slot)
          --slot;
      if (slot < 0 || slot >= a.degree)
        throw invalid_argument("ring order");
      move_backward(a.edges + slot, a.edges + a.degree - 1, a.edges + a.degree);
      a.edges[slot] = uint8_t(e);
      mark = {};
    }
    order = dir = 0;
  }

public:
  explicit Parser(string_view text) : s(text) {}
  MolGraph parse() {
    if (s.empty() || s.size() > 4096)
      throw invalid_argument("SMILES length");
    while (p < s.size()) {
      const char ch = peek();
      if (ch == '(') {
        if (require_next || order || current == none || branches.size() >= 64)
          throw invalid_argument("branch");
        branches.push_back({current, g.count});
        require_next = true;
        ++p;
      } else if (ch == ')') {
        if (branches.empty() || branches.back().count == g.count || order || require_next)
          throw invalid_argument("closing branch");
        current = branches.back().origin;
        branches.pop_back();
        ++p;
      } else if (ch == '.') {
        if (require_next || order || current == none)
          throw invalid_argument("dot bond");
        current = none;
        require_next = true;
        ++p;
      } else if (digit(ch) || ch == '%')
        ring();
      else if (string_view("-=#$:/\\").find(ch) != string_view::npos) {
        if (order || current == none)
          throw invalid_argument("unexpected bond");
        order = ch == '='   ? double_bond
                : ch == '#' ? triple
                : ch == '$' ? quadruple
                : ch == ':' ? aromatic
                            : single;
        dir = ch == '/' ? 1 : ch == '\\' ? -1 : 0;
        ++p;
      } else {
        const int i = atom();
        if (current != none)
          g.connect(current, i, order ? order : inferred(current, i), dir);
        current = i;
        order = dir = 0;
        require_next = false;
      }
    }
    if (require_next || !branches.empty() || order ||
        any_of(marks.begin(), marks.end(), [](Mark m) { return m.atom != none; }))
      throw invalid_argument("unfinished SMILES");
    hydrogens(g);
    perceiveRings(g);
    return g;
  }
};
} // namespace

MolGraph parseSmiles(string_view text) {
  return Parser(text).parse();
}

namespace {
using Mask = array<uint64_t, 2>;
void toggle(Mask &m, int e) {
  m[e / 64] ^= bit(e % 64);
}
bool contains(const Mask &m, int e) {
  return (m[e / 64] & bit(e % 64)) != 0;
}
Mask operator^(const Mask &u, const Mask &v) {
  return {u[0] ^ v[0], u[1] ^ v[1]};
}
int weight(const Mask &m) {
  return popcount(m[0]) + popcount(m[1]);
}
int pivot(const Mask &m) {
  return m[1] ? 127 - countl_zero(m[1]) : 63 - countl_zero(m[0]);
}

bool huckel(const MolGraph &g, const Ring &ring) {
  int pi = 0;
  for (uint64_t nodes = ring.atoms; nodes; nodes &= nodes - 1) {
    const int i = countr_zero(nodes);
    const auto &a = g.atoms[i];
    if (!aromaticElement(a.z) || a.degree + a.hydrogens > 3)
      return false;
    bool unsaturated = false;
    for (int j = 0; j < a.degree; ++j) {
      const auto &b = g.bonds[a.edges[j]];
      if (b.order == double_bond && !b.in_ring && g.atoms[g.neighbor(i, j)].z != 6)
        return false;
      if (b.in_ring && (b.order == double_bond || b.order == aromatic))
        unsaturated = true;
    }
    if (a.charge < 0 && a.z != 5)
      pi += 2;
    else if (a.z == 8 || a.z == 16 || a.z == 34)
      pi += a.charge > 0 ? 1 : 2;
    else if ((a.z == 7 || a.z == 15 || a.z == 33) && a.charge == 0 &&
             (!unsaturated || a.degree + a.hydrogens == 3))
      pi += 2;
    else if ((a.z == 6 && a.charge > 0) || a.z == 5)
      continue;
    else if (unsaturated)
      ++pi;
    else
      return false;
  }
  return pi % 4 == 2;
}
} // namespace

vector<Ring> perceiveRings(MolGraph &g) {
  // Horton candidates from each unweighted shortest-path tree. Edge masks
  // distinguish cycles even when they visit the same atoms in different orders.
  for (int i = 0; i < g.count; ++i)
    g.atoms[i].ring_size = 0;
  for (int e = 0; e < g.edges; ++e)
    g.bonds[e].in_ring = false;
  vector<Mask> candidates;
  int components = 0;
  uint64_t visited = 0;
  for (int root = 0; root < g.count; ++root) {
    if (!(visited & bit(root)))
      ++components;
    uint64_t seen = bit(root);
    int queue[max_atoms] = {root}, tail = 1;
    Mask path[max_atoms]{};
    for (int head = 0; head < tail; ++head) {
      const int i = queue[head];
      for (int j = 0; j < g.atoms[i].degree; ++j) {
        const int e = g.atoms[i].edges[j], n = g.other(e, i);
        if (seen & bit(n))
          continue;
        path[n] = path[i];
        toggle(path[n], e);
        seen |= bit(n);
        queue[tail++] = n;
      }
    }
    visited |= seen;
    for (int e = 0; e < g.edges; ++e) {
      const auto &b = g.bonds[e];
      if (!(seen & bit(b.a)))
        continue;
      Mask cycle = path[b.a] ^ path[b.b];
      toggle(cycle, e);
      if (weight(cycle) > 2)
        candidates.push_back(cycle);
    }
  }
  sort(candidates.begin(), candidates.end(),
       [](const Mask &u, const Mask &v) { return weight(u) != weight(v) ? weight(u) < weight(v) : u < v; });
  candidates.erase(unique(candidates.begin(), candidates.end()), candidates.end());
  array<Mask, max_bonds> basis{};
  vector<Ring> rings;
  for (Mask mask : candidates) {
    Mask row = mask;
    int k = pivot(row);
    while (k >= 0 && weight(basis[k])) {
      row = row ^ basis[k];
      k = pivot(row);
    }
    if (k < 0)
      continue;
    basis[k] = row;
    Ring ring{mask, 0, weight(mask)};
    for (int e = 0; e < g.edges; ++e)
      if (contains(mask, e)) {
        auto &b = g.bonds[e];
        b.in_ring = true;
        ring.atoms |= bit(b.a) | bit(b.b);
        for (int j : {int(b.a), int(b.b)})
          if (!g.atoms[j].ring_size)
            g.atoms[j].ring_size = uint8_t(ring.size);
      }
    rings.push_back(ring);
    if (int(rings.size()) == g.edges - g.count + components)
      break;
  }
  uint64_t aromatic_atoms = 0;
  for (auto &r : rings) {
    r.aromatic = huckel(g, r);
    if (r.aromatic)
      aromatic_atoms |= r.atoms;
  }
  for (int i = 0; i < g.count; ++i) {
    if (g.atoms[i].aromatic && !(aromatic_atoms & bit(i)))
      throw invalid_argument("aromatic atom outside a conjugated 4n+2 ring");
    g.atoms[i].aromatic = (aromatic_atoms & bit(i)) != 0;
  }
  for (auto &r : rings)
    if (r.aromatic)
      for (int e = 0; e < g.edges; ++e)
        if (contains(r.edges, e))
          g.bonds[e].order = aromatic;
  for (int e = 0; e < g.edges; ++e)
    if (g.bonds[e].order == aromatic && !g.bonds[e].in_ring)
      g.bonds[e].order = single; // biaryl link
  hydrogens(g);
  return rings;
}

namespace {
using Ranks = array<int, max_atoms>;
template <class Key> Ranks rankBy(int n, Key key) {
  Ranks order{}, result{};
  iota(order.begin(), order.begin() + n, 0);
  sort(order.begin(), order.begin() + n, [&](int x, int y) { return key(x) < key(y); });
  for (int i = 1; i < n; ++i)
    result[order[i]] = result[order[i - 1]] + (key(order[i]) != key(order[i - 1]));
  return result;
}
Ranks refine(const MolGraph &g, Ranks rank) {
  // CANGEN partition refinement using exact neighbor multisets instead of
  // prime products (the latter can overflow for highly branched structures).
  for (;;) {
    array<array<int, max_neighbors + 1>, max_atoms> keys{};
    for (int i = 0; i < g.count; ++i) {
      auto &key = keys[i];
      key[0] = rank[i];
      const auto &a = g.atoms[i];
      for (int j = 0; j < a.degree; ++j)
        key[j + 1] = 8 * rank[g.neighbor(i, j)] + g.bonds[a.edges[j]].order;
      sort(key.begin() + 1, key.begin() + 1 + a.degree);
    }
    Ranks next = rankBy(g.count, [&](int i) { return keys[i]; });
    if (next == rank)
      return rank;
    rank = next;
  }
}
int parityOf(const vector<int> &order) {
  int p = 1;
  for (size_t i = 0; i < order.size(); ++i)
    for (size_t j = 0; j < i; ++j)
      if (order[j] > order[i])
        p = -p;
  return p;
}
int orientation(const MolGraph &g, int i, const vector<int> &sequence) {
  const auto &a = g.atoms[i];
  if (!a.parity)
    return 0;
  vector<int> permutation;
  for (int n : sequence) {
    if (n == none)
      permutation.push_back(a.degree);
    else {
      int e = g.edge(i, n);
      if (e == none)
        throw invalid_argument("stereo neighbor");
      permutation.push_back(int(find(a.edges, a.edges + a.degree, e) - a.edges));
    }
  }
  return a.parity * parityOf(permutation);
}
string atomToken(const MolGraph &g, int i, int parity) {
  const Atom &a = g.atoms[i];
  string name(symbol(a.z));
  if (a.aromatic)
    name[0] = char(tolower(static_cast<unsigned char>(name[0])));
  if (!a.isotope && !a.atom_class && !a.charge && !parity && organicSubset(a.z)) {
    int used = 0;
    for (int j = 0; j < a.degree; ++j)
      used += multiplicity(g.bonds[a.edges[j]].order);
    if (a.aromatic && (a.z == 5 || a.z == 6 || a.z == 7))
      ++used;
    if (!(a.aromatic && a.z == 7 && a.hydrogens) && (!a.bracket || valence(a, used) == used + a.hydrogens))
      return name;
  }
  string result = "[";
  if (a.isotope)
    result += to_string(a.isotope);
  result += name;
  if (parity)
    result += parity > 0 ? "@@" : "@";
  if (a.hydrogens) {
    result += 'H';
    if (a.hydrogens > 1)
      result += to_string(a.hydrogens);
  }
  if (a.charge) {
    result += a.charge > 0 ? '+' : '-';
    if (abs(a.charge) > 1)
      result += to_string(abs(a.charge));
  }
  if (a.atom_class)
    result += ':' + to_string(a.atom_class);
  return result + ']';
}

class Writer {
  const MolGraph &g;
  Ranks rank;
  Ranks parent{}, visit{};
  vector<int> children[max_atoms], links[max_atoms];
  int number[max_bonds]{}, next = 0, serial = 0;
  int sign[max_bonds]{}, marks[max_bonds]{};

  // A slash may be placed on either branch of a substituted double bond.
  // Pick the same branch after canonical labeling, reversing the direction
  // when relocating a mark. Prefer a shared bond in a conjugated system.
  pair<int, int> mark(int i, int opposite) const {
    int chosen = none, marked = none, dir = 0, lowest = 2 * max_atoms + 1;
    for (int j = 0; j < g.atoms[i].degree; ++j) {
      const int e = g.atoms[i].edges[j], n = g.other(e, i);
      const auto &b = g.bonds[e];
      if (n == opposite || b.order != single)
        continue;
      bool conjugated = false;
      for (int k = 0; k < g.atoms[n].degree; ++k)
        conjugated |= g.bonds[g.atoms[n].edges[k]].order == double_bond;
      const int key = rank[n] + (conjugated ? 0 : max_atoms);
      if (key < lowest) {
        chosen = e;
        lowest = key;
      }
      if (b.direction) {
        const int outward = b.a == i ? b.direction : -b.direction;
        if (dir == outward)
          throw invalid_argument("conflicting directional bonds");
        dir = outward;
        marked = e;
      }
    }
    if (marked == none)
      return {none, 0};
    if (chosen != marked)
      dir = -dir;
    return {chosen, g.bonds[chosen].a == i ? dir : -dir};
  }
  void normalizeDirections() {
    for (int e = 0; e < g.edges; ++e)
      if (g.bonds[e].order == double_bond) {
        const auto &b = g.bonds[e];
        auto [left, l] = mark(b.a, b.b);
        auto [right, r] = mark(b.b, b.a);
        if (!l || !r)
          continue;
        if ((marks[left] && marks[left] != l) || (marks[right] && marks[right] != r)) {
          l = -l;
          r = -r;
        }
        marks[left] = l;
        marks[right] = r;
      }
  }

  void walk(int i, int from) {
    parent[i] = from;
    visit[i] = ++serial;
    vector<int> adjacent;
    for (int j = 0; j < g.atoms[i].degree; ++j)
      adjacent.push_back(g.neighbor(i, j));
    sort(adjacent.begin(), adjacent.end(), [&](int u, int v) { return rank[u] < rank[v]; });
    for (int n : adjacent) {
      if (n == from || parent[n] == i)
        continue;
      if (visit[n]) {
        if (visit[n] < visit[i]) {
          links[n].push_back(i);
          links[i].push_back(n);
        }
      } else {
        children[i].push_back(n);
        walk(n, i);
      }
    }
  }
  void orientSlashes(int e, int factor) {
    if (sign[e])
      return;
    sign[e] = factor;
    for (int i : {int(g.bonds[e].a), int(g.bonds[e].b)}) {
      for (int j = 0; j < g.atoms[i].degree; ++j) {
        const int other = g.atoms[i].edges[j];
        if (marks[other] || g.bonds[other].order == double_bond)
          orientSlashes(other, factor);
      }
    }
  }
  string bondToken(int i, int n) {
    int e = g.edge(i, n);
    const auto &b = g.bonds[e];
    if (marks[e]) {
      const int dir = b.a == i ? marks[e] : -marks[e];
      if (!sign[e])
        orientSlashes(e, dir);
      return sign[e] * dir > 0 ? "/" : "\\";
    }
    if (b.order == double_bond)
      return "=";
    if (b.order == triple)
      return "#";
    if (b.order == quadruple)
      return "$";
    if (b.order == single && g.atoms[i].aromatic && g.atoms[n].aromatic)
      return "-";
    return "";
  }
  string encode(int i) {
    vector<int> order;
    if (parent[i] != none)
      order.push_back(parent[i]);
    else if (g.atoms[i].hydrogens)
      order.push_back(none);
    sort(links[i].begin(), links[i].end(), [&](int u, int v) { return visit[u] < visit[v]; });
    order.insert(order.end(), links[i].begin(), links[i].end());
    order.insert(order.end(), children[i].begin(), children[i].end());
    string result = atomToken(g, i, orientation(g, i, order));
    for (int n : links[i]) {
      int &id = number[g.edge(i, n)];
      if (!id) {
        id = ++next;
        result += bondToken(i, n);
      }
      if (id > 9)
        result += '%';
      result += to_string(id);
    }
    for (int n : children[i]) {
      const bool branch = n != children[i].back();
      if (branch)
        result += '(';
      result += bondToken(i, n);
      result += encode(n);
      if (branch)
        result += ')';
    }
    return result;
  }

public:
  Writer(const MolGraph &graph, Ranks ranks) : g(graph), rank(ranks) { parent.fill(none); }
  string run() {
    const int root = int(min_element(rank.begin(), rank.begin() + g.count) - rank.begin());
    normalizeDirections();
    walk(root, none);
    return encode(root);
  }
};
bool interchangeable(const MolGraph &g, int i, int j) {
  // Prune permutations of identical terminal groups only when the common
  // neighbor has no tetrahedral or directional stereo information.
  if (g.atoms[i].degree != 1 || g.atoms[j].degree != 1)
    return false;
  const int n = g.neighbor(i, 0);
  return n == g.neighbor(j, 0) && !g.atoms[n].parity && !g.bonds[g.atoms[i].edges[0]].direction &&
         !g.bonds[g.atoms[j].edges[0]].direction;
}
void individualize(const MolGraph &g, Ranks rank, string &best, int &budget) {
  if (--budget < 0)
    throw length_error("canonical labeling search limit");
  rank = refine(g, rank);
  Ranks count{};
  for (int i = 0; i < g.count; ++i)
    ++count[rank[i]];
  int tie = none;
  for (int j = 0; j < g.count; ++j)
    if (count[j] > 1 && (tie == none || count[j] < count[tie]))
      tie = j;
  if (tie == none) {
    string text = Writer(g, rank).run();
    if (best.empty() || text < best)
      best = move(text);
    return;
  }
  for (int i = 0; i < g.count; ++i)
    if (rank[i] == tie) {
      bool twin = false;
      for (int j = 0; j < i; ++j)
        if (rank[j] == tie && interchangeable(g, i, j))
          twin = true;
      if (twin)
        continue;
      Ranks next = rank;
      for (int j = 0; j < g.count; ++j)
        if (rank[j] > tie || (j != i && rank[j] == tie))
          ++next[j];
      individualize(g, next, best, budget);
    }
}
} // namespace
string canonicalSmiles(const MolGraph &graph) {
  vector<string> parts;
  uint64_t todo = graph.count == 64 ? ~uint64_t{0} : bit(graph.count) - 1;
  while (todo) {
    const auto mask = graph.fragment(countr_zero(todo));
    todo &= ~mask;
    const MolGraph g = graph.subset(mask);
    Ranks rank = rankBy(g.count, [&g](int i) {
      const auto &a = g.atoms[i];
      return tuple(a.degree, a.z, a.charge, a.isotope, a.hydrogens, a.aromatic, a.atom_class, abs(a.parity));
    });
    int budget = 32768;
    string text;
    individualize(g, rank, text, budget);
    parts.push_back(move(text));
  }
  sort(parts.begin(), parts.end());
  string result;
  for (const auto &s : parts) {
    if (!result.empty())
      result += '.';
    result += s;
  }
  return result;
}

namespace {
// Each node represents one path in the rooted CIP digraph. Duplicate nodes
// terminate at ring closures and at the phantom ends of multiple bonds.
struct LigandNode {
  int atom, previous, z;
  uint64_t visited;
  int duplicate_depth = 0, parent = 0;
};
struct Priority {
  vector<int> atomic_numbers, duplicate_ranks, isotopes, geometry;
  auto operator<=>(const Priority &) const = default;
};
int naturalIsotope(int z) {
  switch (z) {
  case 1:
    return 1;
  case 5:
    return 11;
  case 6:
    return 12;
  case 7:
    return 14;
  case 8:
    return 16;
  case 9:
    return 19;
  case 14:
    return 28;
  case 15:
    return 31;
  case 16:
    return 32;
  case 17:
    return 35;
  case 35:
    return 79;
  case 53:
    return 127;
  default:
    return 2 * z;
  }
}
Priority ligand(const MolGraph &g, int center, int start, const Ranks &geometry) {
  Priority score;
  vector<LigandNode> layer;
  if (start == none)
    layer.push_back({none, center, 1, 0});
  else
    layer.push_back({start, center, g.atoms[start].z, bit(center) | bit(start)});
  // Priorities are compared by rule over the complete graph, not by mass
  // before the next sphere of atomic numbers has been considered.
  for (int depth = 1; !layer.empty() && depth <= g.count + 1; ++depth) {
    if (layer.size() > 16384)
      throw length_error("stereo digraph");
    vector<LigandNode> next;
    for (const auto &n : layer) {
      const Atom *a = n.atom == none ? nullptr : &g.atoms[n.atom];
      score.atomic_numbers.push_back(n.z);
      score.duplicate_ranks.push_back(n.duplicate_depth ? -n.duplicate_depth : 0);
      score.isotopes.push_back(a && a->isotope ? a->isotope : naturalIsotope(n.z));
      score.geometry.push_back(a ? geometry[n.atom] : 0);
      if (!a || n.duplicate_depth)
        continue;
      vector<LigandNode> children;
      for (int j = 0; j < a->hydrogens; ++j)
        children.push_back({none, n.atom, 1, 0});
      int aromatic_z = 0, aromatic_count = 0;
      for (int j = 0; j < a->degree; ++j) {
        const int k = g.neighbor(n.atom, j), z = g.atoms[k].z;
        const auto &b = g.bonds[a->edges[j]];
        if (k != n.previous) {
          children.push_back(
              {k, n.atom, z, n.visited | bit(k), (n.visited & bit(k)) ? (k == center ? 1 : depth) : 0});
        }
        for (int p = 1; p < multiplicity(b.order); ++p)
          children.push_back({k, n.atom, z, 0, depth});
        if (b.order == aromatic) {
          aromatic_z += z;
          ++aromatic_count;
        }
      }
      if (aromatic_count && (a->z == 6 || (a->z == 7 && a->degree == 2 && !a->hydrogens)))
        children.push_back({none, n.atom, aromatic_z / aromatic_count, 0, depth});
      sort(children.begin(), children.end(), [](const LigandNode &u, const LigandNode &v) {
        return tuple(u.z, -u.duplicate_depth) > tuple(v.z, -v.duplicate_depth);
      });
      // Order equivalent siblings by their descending attached-atom lists.
      for (auto &child : children)
        child.parent = n.parent;
      next.insert(next.end(), children.begin(), children.end());
    }
    score.atomic_numbers.push_back(-1);
    stable_sort(next.begin(), next.end(), [&](const LigandNode &u, const LigandNode &v) {
      if (u.parent != v.parent)
        return u.parent < v.parent;
      if (u.z != v.z)
        return u.z > v.z;
      if (u.duplicate_depth != v.duplicate_depth)
        return u.duplicate_depth < v.duplicate_depth;
      auto attached = [&](const LigandNode &x) {
        array<int, 32> numbers{};
        if (x.atom == none || x.duplicate_depth)
          return numbers;
        const auto &a = g.atoms[x.atom];
        int count = 0;
        for (int j = 0; j < a.degree; ++j) {
          const int k = g.neighbor(x.atom, j);
          const int copies = multiplicity(g.bonds[a.edges[j]].order) - (k == x.previous);
          for (int c = 0; c < copies && count < 32; ++c)
            numbers[count++] = g.atoms[k].z;
        }
        for (int j = 0; j < a.hydrogens && count < 32; ++j)
          numbers[count++] = 1;
        sort(numbers.begin(), numbers.end(), greater<int>());
        return numbers;
      };
      return attached(u) > attached(v);
    });
    int parent = 0;
    for (auto &x : next)
      x.parent = parent++;
    layer = move(next);
  }
  return score;
}
vector<int> ligands(const MolGraph &g, int i, int exclude = none) {
  vector<int> result;
  for (int j = 0; j < g.atoms[i].degree; ++j) {
    int n = g.neighbor(i, j);
    if (n != exclude)
      result.push_back(n);
  }
  result.insert(result.end(), g.atoms[i].hydrogens, none);
  return result;
}
int endDirection(const MolGraph &g, int i, int opposite, const Ranks &geometry) {
  vector<int> ends = ligands(g, i, opposite);
  if (ends.size() != 2)
    return 0;
  Priority a = ligand(g, i, ends[0], geometry), b = ligand(g, i, ends[1], geometry);
  if (a == b)
    return 0;
  int orientation = 0;
  for (int j = 0; j < 2; ++j)
    if (ends[j] != none) {
      const auto &bond = g.bonds[g.edge(i, ends[j])];
      if (!bond.direction)
        continue;
      int dir = bond.a == i ? bond.direction : -bond.direction;
      if ((a > b) != (j == 0))
        dir = -dir;
      if (orientation && orientation != dir)
        throw invalid_argument("inconsistent alkene directions");
      orientation = dir;
    }
  return orientation;
}
} // namespace
vector<Stereo> stereochemistry(const MolGraph &g) {
  vector<Stereo> result;
  Ranks geometry{};
  for (int i = 0; i < g.edges; ++i) {
    const auto &b = g.bonds[i];
    if (b.order != double_bond)
      continue;
    const int left = endDirection(g, b.a, b.b, geometry), right = endDirection(g, b.b, b.a, geometry);
    if (!left || !right)
      continue;
    const char assignment = left == right ? 'Z' : 'E';
    geometry[b.a] = geometry[b.b] = assignment == 'Z' ? 2 : 1;
    result.push_back({b.a, b.b, assignment});
  }
  for (int i = 0; i < g.count; ++i)
    if (g.atoms[i].parity) {
      const auto neighbors = ligands(g, i);
      if (neighbors.size() != 4)
        continue;
      array<Priority, 4> priorities;
      for (int j = 0; j < 4; ++j)
        priorities[j] = ligand(g, i, neighbors[j], geometry);
      int parity = g.atoms[i].parity;
      for (int j = 0; j < 4; ++j)
        for (int k = 0; k < j; ++k) {
          if (priorities[k] == priorities[j])
            parity = 0;
          if (priorities[k] < priorities[j])
            parity = -parity;
        }
      if (parity)
        result.push_back({i, none, parity > 0 ? 'R' : 'S'});
    }
  return result;
}

namespace {
int attached(const MolGraph &g, int i, int z, int order = 0, int except = none) {
  const auto &a = g.atoms[i];
  for (int j = 0; j < a.degree; ++j) {
    const int n = g.neighbor(i, j);
    if (n != except && g.atoms[n].z == z && (!order || order == g.bonds[a.edges[j]].order))
      return n;
  }
  return none;
}
int neighborsOf(const MolGraph &g, int i, int z) {
  int count = 0;
  for (int j = 0; j < g.atoms[i].degree; ++j)
    count += g.atoms[g.neighbor(i, j)].z == z;
  return count;
}
bool tertButyl(const MolGraph &g, int i, int exclude) {
  if (g.atoms[i].z != 6 || g.atoms[i].degree != 4)
    return false;
  for (int j = 0; j < 4; ++j) {
    int k = g.neighbor(i, j);
    if (k != exclude && (g.atoms[k].z != 6 || g.atoms[k].hydrogens != 3))
      return false;
  }
  return true;
}
bool unsaturated(const MolGraph &g, int i) {
  for (int j = 0; j < g.atoms[i].degree; ++j)
    if (g.bonds[g.atoms[i].edges[j]].order != single)
      return true;
  return false;
}
bool carbonyl(const MolGraph &g, int i) {
  return g.atoms[i].z == 6 && attached(g, i, 8, double_bond) != none;
}
bool conjugated(const MolGraph &g, int i, int other = none) {
  for (int j = 0; j < g.atoms[i].degree; ++j) {
    int k = g.neighbor(i, j);
    if (k != other && g.bonds[g.atoms[i].edges[j]].order == single &&
        (g.atoms[k].aromatic || unsaturated(g, k)))
      return true;
  }
  return false;
}
} // namespace
string_view groupName(Group group) {
  static constexpr string_view names[] = {
      "alkane",          "alkene", "alkyne", "arene",       "alkyl_halide", "aryl_halide",
      "alcohol",         "phenol", "ether",  "epoxide",     "aldehyde",     "ketone",
      "carboxylic_acid", "ester",  "amide",  "acyl_halide", "anhydride",    "amine",
      "nitrile",         "nitro",  "thiol",  "sulfide",     "sulfoxide",    "sulfone",
      "carbamate",       "Boc",    "TBS",    "Grignard",    "allylic",      "benzylic",
      "conjugated",      "enol"};
  const uint32_t mask = static_cast<uint32_t>(group);
  if (!has_single_bit(mask))
    throw invalid_argument("expected one group");
  return names[countr_zero(mask)];
}
const FunctionalSite *Molecule::find(Group group, int center) const {
  for (const auto &s : sites)
    if (s.group == group && (center == none || s.center == center))
      return &s;
  return nullptr;
}
vector<FunctionalSite> classify(const MolGraph &g, const vector<Ring> &rings) {
  vector<FunctionalSite> result;
  auto add = [&](Group group, int center, int other = none, int extra = none, bool conj = false) {
    result.push_back({group, center, other, extra, g.atoms[center].ring_size, conj});
    if (conj)
      result.push_back({Group::Conjugated, center, other, extra, g.atoms[center].ring_size, true});
  };
  for (const auto &r : rings)
    if (r.aromatic)
      add(Group::Arene, countr_zero(r.atoms));
  for (int i = 0; i < g.count; ++i) {
    const auto &a = g.atoms[i];
    if (a.z == 6) {
      const int ox = attached(g, i, 8, double_bond);
      if (ox != none) {
        const int o = attached(g, i, 8, single), n = attached(g, i, 7, single);
        int x = none;
        for (int j = 0; j < a.degree; ++j)
          if (halogen(g.atoms[g.neighbor(i, j)].z))
            x = g.neighbor(i, j);
        bool conj = conjugated(g, i, ox);
        if (n != none && o != none) {
          add(Group::Carbamate, i, ox, n, conj);
          const int c = attached(g, o, 6, single, i);
          if (c != none && tertButyl(g, c, o))
            add(Group::Boc, n, i, o);
        } else if (n != none)
          add(Group::Amide, i, ox, n, conj);
        else if (x != none)
          add(Group::AcylHalide, i, ox, x, conj);
        else if (o != none) {
          int other = attached(g, o, 6, single, i);
          Group type = (other == none) ? Group::Acid : carbonyl(g, other) ? Group::Anhydride : Group::Ester;
          add(type, i, ox, o, conj);
        } else
          add(a.hydrogens ? Group::Aldehyde : Group::Ketone, i, ox, none, conj);
        continue;
      }
      if (!unsaturated(g, i)) {
        if (a.hydrogens && (neighborsOf(g, i, 6) == a.degree))
          add(Group::Alkane, i);
        for (int j = 0; j < a.degree; ++j) {
          int k = g.neighbor(i, j);
          if (g.atoms[k].aromatic)
            add(Group::Benzylic, i, k);
          else if (attached(g, k, 6, double_bond) != none)
            add(Group::Allylic, i, k);
        }
      }
      for (int j = 0; j < a.degree; ++j) {
        const int k = g.neighbor(i, j), z = g.atoms[k].z, order = g.bonds[a.edges[j]].order;
        if (z == 6 && k > i && (order == double_bond || order == triple))
          add(order == double_bond ? Group::Alkene : Group::Alkyne, i, k, none,
              conjugated(g, i, k) || conjugated(g, k, i));
        if (z == 7 && order == triple)
          add(Group::Nitrile, i, k);
        if (halogen(z) && order == single && (a.aromatic || !unsaturated(g, i)))
          add(a.aromatic ? Group::ArylHalide : Group::AlkylHalide, i, k);
        if (z == 12) {
          for (int m = 0; m < g.atoms[k].degree; ++m) {
            const int x = g.neighbor(k, m);
            if (halogen(g.atoms[x].z))
              add(Group::Grignard, i, k, x);
          }
        }
      }
    } else if (a.z == 8) {
      const int c = attached(g, i, 6, single);
      if (c == none || carbonyl(g, c))
        continue;
      if (a.hydrogens || (a.degree == 1 && a.charge < 0)) {
        add(g.atoms[c].aromatic ? Group::Phenol : unsaturated(g, c) ? Group::Enol : Group::Alcohol, i, c);
      } else if (a.degree == 2) {
        const int second = attached(g, i, 6, single, c);
        if (second != none && !carbonyl(g, second))
          add(a.ring_size == 3 ? Group::Epoxide : Group::Ether, i, c, second);
        const int si = attached(g, i, 14);
        if (si != none && neighborsOf(g, si, 6) == 3) {
          int methyl = 0, tert = 0;
          for (int j = 0; j < g.atoms[si].degree; ++j) {
            int k = g.neighbor(si, j);
            methyl += g.atoms[k].z == 6 && g.atoms[k].hydrogens == 3;
            tert += tertButyl(g, k, si);
          }
          if (tert == 1 && methyl == 2)
            add(Group::TBS, i, si, c);
        }
      }
    } else if (a.z == 7 && !a.aromatic) {
      if (neighborsOf(g, i, 8) >= 2 && attached(g, i, 8, double_bond) != none)
        add(Group::Nitro, i);
      else if (!unsaturated(g, i) && neighborsOf(g, i, 6) > 0 && a.degree <= 3) {
        bool acyl = false;
        for (int j = 0; j < a.degree; ++j)
          acyl |= carbonyl(g, g.neighbor(i, j));
        if (!acyl)
          add(Group::Amine, i, attached(g, i, 6));
      }
    } else if (a.z == 16 && !a.aromatic && attached(g, i, 6) != none) {
      int oxides = 0;
      for (int j = 0; j < a.degree; ++j)
        oxides += g.atoms[g.neighbor(i, j)].z == 8 && g.bonds[a.edges[j]].order == double_bond;
      add(oxides >= 2   ? Group::Sulfone
          : oxides      ? Group::Sulfoxide
          : a.hydrogens ? Group::Thiol
                        : Group::Sulfide,
          i);
    }
  }
  return result;
}

namespace {
bool aromaticNeighbor(const MolGraph &g, int i) {
  for (int j = 0; j < g.atoms[i].degree; ++j)
    if (g.atoms[g.neighbor(i, j)].aromatic)
      return true;
  return false;
}
// Wildman & Crippen (1999), neutral fragment contributions. Hydrogens on
// the heavy atom are counted by their own atom type, including acid protons.
double fragmentLogP(const MolGraph &g, int i) {
  const auto &a = g.atoms[i];
  int carbon = neighborsOf(g, i, 6), h = a.hydrogens + neighborsOf(g, i, 1);
  const bool ar = aromaticNeighbor(g, i);
  switch (a.z) {
  case 1:
    return a.degree ? 0 : .1125;
  case 6: {
    double contribution = .08129;
    if (a.aromatic) {
      contribution = h ? .1581 : .2955;
      for (int j = 0; j < a.degree; ++j) {
        const int k = g.neighbor(i, j);
        if (g.bonds[a.edges[j]].order == aromatic)
          continue;
        switch (g.atoms[k].z) {
        case 6:
          contribution = g.atoms[k].aromatic ? .167 : .136;
          break;
        case 7:
          contribution = .4619;
          break;
        case 8:
          contribution = .5437;
          break;
        case 9:
          contribution = 0;
          break;
        case 16:
          contribution = .1893;
          break;
        case 17:
          contribution = .245;
          break;
        case 35:
          contribution = .198;
          break;
        case 53:
          contribution = 0;
          break;
        }
      }
    } else if (attached(g, i, 6, triple) != none || attached(g, i, 7, triple) != none)
      contribution = .0017;
    else if (unsaturated(g, i))
      contribution = attached(g, i, 6, double_bond) == none ? -.2783 : ar ? .264 : .1551;
    else if (carbon + h == 4) {
      static constexpr double benzyl[] = {-.0967, .1153, -.0516, .08452};
      contribution = ar ? benzyl[clamp(h, 0, 3)] : h >= 2 ? .1441 : 0;
    } else
      contribution = h >= 2 ? -.2035 : -.2051;
    return contribution + .123 * h;
  }
  case 7:
    if (a.aromatic)
      return (a.charge ? -.0526 : -.3239) + .2142 * h;
    if (a.charge > 0)
      return (h ? -1.95 : -.3396) + .2142 * h;
    if (attached(g, i, 6, triple) != none)
      return .01508;
    if (unsaturated(g, i))
      return (h ? .08387 : .1836) + .2142 * h;
    return (h > 1 ? (ar ? -1.027 : -1.019) : h ? (ar ? -.5188 : -.7096) : (ar ? -.4458 : -.3187)) + .2142 * h;
  case 8: {
    const int c = attached(g, i, 6);
    if (a.aromatic)
      return .1552;
    if (h)
      return -.2893 + h * (c != none && carbonyl(g, c) ? .298 : -.2677);
    if (a.charge < 0)
      return c != none && carbonyl(g, c) ? -1.326 : -1.189;
    if (c != none && attached(g, i, 6, double_bond) != none) {
      if (aromaticNeighbor(g, c))
        return .1129;
      return g.atoms[c].hydrogens ? .1552 : -.1526;
    }
    return ar ? -.4195 : -.0684;
  }
  case 9:
    return a.charge ? -2.996 : .4202;
  case 15:
    return .8612;
  case 16:
    return (a.aromatic ? .6237 : unsaturated(g, i) ? -.0024 : .6482) + .1125 * h;
  case 17:
    return a.charge ? -2.996 : .6895;
  case 35:
    return a.charge ? -2.996 : .8456;
  case 53:
    return a.charge ? -2.996 : .8857;
  default:
    return a.charge ? -2.996 : -.38;
  }
}
double massOf(int z) {
  constexpr double weights[] = {
      0,      1.008,  4.0026, 6.94,   9.012,  10.81,  12.011, 14.007, 15.999, 18.998,  20.18,
      22.99,  24.305, 26.982, 28.085, 30.974, 32.06,  35.45,  39.948, 39.098, 40.078,  44.956,
      47.867, 50.942, 51.996, 54.938, 55.845, 58.933, 58.693, 63.546, 65.38,  69.723,  72.63,
      74.922, 78.971, 79.904, 83.798, 85.468, 87.62,  88.906, 91.224, 92.906, 95.95,   98,
      101.07, 102.91, 106.42, 107.87, 112.41, 114.82, 118.71, 121.76, 127.60, 126.904, 131.29};
  return z < int(size(weights)) ? weights[z] : round(2.5 * z);
}
} // namespace
double crippenLogP(const MolGraph &g) {
  double total = 0;
  for (int i = 0; i < g.count; ++i)
    total += fragmentLogP(g, i);
  return total;
}
double estimateBoilingPoint(const MolGraph &g, const vector<FunctionalSite> &sites) {
  // Extended Joback groups and the piecewise Stein-Brown correction, Kelvin.
  double tb = 198.2;
  uint64_t counted = 0;
  for (const auto &s : sites) {
    if (counted & bit(s.center))
      continue;
    double group = 0;
    bool include_extra = false;
    switch (s.group) {
    case Group::Aldehyde:
      group = 83.38;
      break;
    case Group::Ketone:
      group = s.ring_size ? 94.76 : 71.53;
      break;
    case Group::Ester:
      group = s.ring_size ? 172.49 : 78.85;
      include_extra = true;
      break;
    case Group::Acid:
      group = 169.83;
      include_extra = true;
      break;
    case Group::Amide: {
      int h = g.atoms[s.extra].hydrogens;
      group = h >= 2 ? 230.39 : h ? (s.ring_size ? 246.13 : 225.09) : (s.ring_size ? 180.22 : 142.77);
      include_extra = true;
      break;
    }
    case Group::Nitrile:
      group = aromaticNeighbor(g, s.center) ? 95.43 : 119.16;
      break;
    default:
      continue;
    }
    tb += group;
    counted |= bit(s.center) | bit(s.partner);
    if (include_extra)
      counted |= bit(s.extra);
  }
  for (int i = 0; i < g.count; ++i)
    if (!(counted & bit(i))) {
      const auto &a = g.atoms[i];
      const int h = a.hydrogens, c = attached(g, i, 6);
      const bool ring = a.ring_size != 0, ar = aromaticNeighbor(g, i);
      switch (a.z) {
      case 6:
        if (a.aromatic) {
          int aromatic_edges = 0;
          for (int j = 0; j < a.degree; ++j)
            aromatic_edges += g.bonds[a.edges[j]].order == aromatic;
          tb += h ? 28.53 : aromatic_edges == 3 ? 45.46 : 30.76;
        } else if (attached(g, i, 6, triple) != none)
          tb += h ? 21.71 : 32.99;
        else if (unsaturated(g, i))
          tb += h >= 2 ? 16.44 : h ? (ring ? 28.03 : 27.95) : (ring ? 28.19 : 23.58);
        else
          tb += h >= 3   ? 21.98
                : h == 2 ? (ring ? 26.44 : 24.22)
                : h      ? (ring ? 21.66 : 11.86)
                         : (ring ? 11.12 : 4.50);
        break;
      case 7:
        if (a.aromatic)
          tb += 39.88;
        else if (neighborsOf(g, i, 8) == 2)
          tb += 113.99;
        else if (unsaturated(g, i))
          tb += h ? 73.40 : ring ? 43.54 : 31.32;
        else
          tb += h >= 2 ? (ar ? 86.63 : 61.98) : h ? (ring ? 65.50 : 45.28) : (ring ? 32.77 : 25.78);
        break;
      case 8:
        if (attached(g, i, 7) != none || attached(g, i, 16) != none)
          break;
        if (!h)
          tb += ring ? 32.98 : 25.16;
        else if (ar)
          tb += 70.48;
        else if (c == none || g.atoms[c].hydrogens == 3)
          tb += 106.27;
        else
          tb += g.atoms[c].hydrogens >= 2 ? 88.46 : g.atoms[c].hydrogens ? 80.63 : 69.32;
        break;
      case 9:
        tb += ar ? -7.81 : .13;
        break;
      case 16:
        tb += neighborsOf(g, i, 8) >= 2 ? 171.58 : neighborsOf(g, i, 8) ? 154.5 : h ? 81.71 : 69.42;
        break;
      case 17:
        tb += ar                          ? 36.79
              : c == none                 ? 34.08
              : g.atoms[c].hydrogens >= 2 ? 62.63
              : g.atoms[c].hydrogens      ? 49.41
                                          : 36.23;
        break;
      case 35:
        tb += ar ? 61.85 : 76.28;
        break;
      case 53:
        tb += ar ? 99.93 : 111.67;
        break;
      default:
        break;
      }
    }
  return tb + (tb <= 700 ? -94.84 + .5577 * tb - .0007705 * tb * tb : 282.7 - .5209 * tb) - 273.15;
}
Molecule perceive(MolGraph graph) {
  if (!graph.count)
    throw invalid_argument("empty molecule");
  Molecule m;
  hydrogens(graph);
  m.rings = perceiveRings(graph);
  m.graph = graph;
  m.canonical = canonicalSmiles(graph);
  m.sites = classify(graph, m.rings);
  for (const auto &s : m.sites)
    m.groups |= static_cast<uint32_t>(s.group);
  m.stereo = stereochemistry(graph);
  map<string, int> atoms;
  for (int i = 0; i < graph.count; ++i) {
    const auto &a = graph.atoms[i];
    ++atoms[string(symbol(a.z))];
    if (a.hydrogens)
      atoms["H"] += a.hydrogens;
    m.charge += a.charge;
    m.mass += (a.isotope ? double(a.isotope) : massOf(a.z)) + a.hydrogens * massOf(1);
  }
  auto write = [&](const string &name, int count) {
    m.formula += name;
    if (count > 1)
      m.formula += to_string(count);
  };
  if (atoms.contains("C")) {
    write("C", atoms["C"]);
    atoms.erase("C");
    if (atoms.contains("H")) {
      write("H", atoms["H"]);
      atoms.erase("H");
    }
  }
  for (const auto &[name, count] : atoms)
    write(name, count);
  if (m.charge) {
    if (abs(m.charge) > 1)
      m.formula += to_string(abs(m.charge));
    m.formula += m.charge > 0 ? '+' : '-';
  }
  m.logP = crippenLogP(graph);
  m.bp_c = estimateBoilingPoint(graph, m.sites);
  return m;
}
Molecule perceive(string_view text) {
  return perceive(parseSmiles(text));
}

double aValue(const MolGraph &g, int ring_atom, int substituent) {
  const auto &a = g.atoms[substituent];
  switch (a.z) {
  case 1:
    return 0;
  case 6:
    if (a.aromatic)
      return 2.9;
    if (tertButyl(g, substituent, ring_atom))
      return 5.5;
    if (carbonyl(g, substituent))
      return 1.25;
    return a.hydrogens >= 3 ? 1.74 : a.hydrogens == 2 ? 1.8 : 2.15;
  case 7:
    return 1.23;
  case 8:
    return a.hydrogens ? .87 : .75;
  case 9:
    return .25;
  case 17:
    return .43;
  case 35:
    return .38;
  case 53:
    return .47;
  default:
    return 1.;
  }
}
Chair chairDistribution(const Molecule &m, int center, int substituent, int beta, double temp_c) {
  const MolGraph &g = m.graph;
  requireAtom(g, center);
  requireAtom(g, substituent);
  if (g.edge(center, substituent) == none || !(temp_c > -273.15))
    throw invalid_argument("chair");
  for (const auto &ring : m.rings) {
    if (ring.size != 6 || !ring.contains(center) || ring.contains(substituent) ||
        (beta != none && !ring.contains(beta)))
      continue;
    int cycle[6] = {center};
    bool saturated = true;
    for (int p = 0; p < 6; ++p) {
      const int i = cycle[p];
      const auto &a = g.atoms[i];
      if (a.z != 6 || unsaturated(g, i)) {
        saturated = false;
        break;
      }
      for (int j = 0; j < a.degree && p < 5; ++j) {
        const int n = g.neighbor(i, j);
        if (contains(ring.edges, a.edges[j]) && (!p || n != cycle[p - 1])) {
          cycle[p + 1] = n;
          break;
        }
      }
    }
    if (!saturated)
      continue;
    // The same cyclic ordering at every center gives an absolute face.
    // On one chair the axial face alternates + - + -, on its flip - + - +.
    double energy[2]{};
    int reference = 0;
    bool blocked = false;
    for (int p = 0; p < 6; ++p) {
      const int i = cycle[p], prev = cycle[(p + 5) % 6], next = cycle[(p + 1) % 6];
      const auto &a = g.atoms[i];
      if (i == beta && !a.hydrogens)
        blocked = true;
      for (int j = 0; j < a.degree; ++j) {
        int k = g.neighbor(i, j);
        if (k == prev || k == next)
          continue;
        int face = orientation(g, i, {prev, next, k});
        if (!p && k == substituent) {
          reference = face ? face : 1;
          face = reference;
        }
        const double cost = aValue(g, i, k);
        if (!face || !g.atoms[center].parity) {
          if (!p && k == substituent)
            energy[0] += cost;
          continue;
        }
        int axial = (p % 2 ? -face : face) == reference ? 0 : 1;
        energy[axial] += cost;
        if (i == beta && !axial)
          blocked = true;
      }
    }
    const double rt = .00198720425864 * (273.15 + temp_c);
    double axial = 1. / (1 + exp(clamp((energy[0] - energy[1]) / rt, -700., 700.)));
    // Axial O-acyl groups are more crowded than the equatorial rotamer.
    double factor = (1 - axial) + axial * exp(-1.35 / rt);
    return {true, axial, blocked ? 0 : axial, factor};
  }
  return {};
}
} // namespace chem::organic
