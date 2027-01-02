#include "organic/organic_rewriter.hpp"
#include "solvers/chemistry.hpp"
#include "solvers/thermal_phase.hpp"
#include "solvers/gas_system.hpp"
#include <bit>
#include <cmath>
#include <stdexcept>

using namespace std;
namespace chem::organic {
namespace {
Compound component(const Vessel &v, SpeciesId id) {
  const auto &s = v.mol.registry()[id];
  const double available = s.name == "Ac" ? max(0., v.get(id) - v.get("boundAc")) : v.get(id);
  return {id, s.molecule, available};
}
} // namespace
bool Compound::same(const Compound &other) const {
  return id == other.id && (id != no_species || molecule == other.molecule ||
                            (molecule && other.molecule && molecule->canonical == other.molecule->canonical));
}
vector<Compound> mixture(const Vessel &v, bool solids) {
  vector<Compound> result;
  for (auto id : v.mol.ids()) {
    const auto &s = v.mol.registry()[id];
    if (s.molecule && (solids || s.phase != Phase::solid) && v.get(id) > 1e-16)
      result.push_back({id, s.molecule, v.get(id)});
  }
  for (const auto &[_, p] : v.products)
    if (p.moles > 1e-16)
      result.push_back({no_species, p.molecule, p.moles});
  return result;
}
Compound identify(const Vessel &v, MolGraph g) {
  auto m = perceive(g);
  const auto &idx = v.data().organic_ids;
  if (auto it = idx.find(m.canonical); it != idx.end())
    return component(v, it->second);
  if (auto it = v.products.find(m.canonical); it != v.products.end())
    return {no_species, it->second.molecule, it->second.moles};
  return {no_species, make_shared<const Molecule>(move(m)), 0};
}
void addAmount(Vessel &v, const Compound &c, double delta) {
  if (!isfinite(delta))
    throw invalid_argument("molecular amount");
  if (c.id != no_species) {
    double updated = v.get(c.id) + delta;
    if (updated < -1e-12 || !isfinite(updated))
      throw invalid_argument("substrate underflow");
    v.mol[c.id] = max(0., updated);
    return;
  }
  const auto &key = c.molecule->canonical;
  auto &entry = v.products[key];
  entry.molecule = c.molecule;
  entry.moles += delta;
  if (entry.moles < -1e-12 || !isfinite(entry.moles))
    throw invalid_argument("product underflow");
  if (entry.moles <= 0)
    v.products.erase(key);
  // Changes to a dynamic ion also invalidate cached speciation.
  v.equilibrium.volume = -1;
}
double amountOf(const Vessel &v, string_view smiles) {
  return identify(v, parseSmiles(smiles)).moles;
}

void Transformation::change(const Compound &compound, double coefficient) {
  for (auto &c : changes)
    if (c.component.same(compound)) {
      c.coefficient += coefficient;
      return;
    }
  changes.push_back({compound, coefficient});
}
void Transformation::named(const Vessel &v, string_view name, double coefficient) {
  change(component(v, v.mol.registry().require(name)), coefficient);
}
void Transformation::product(const Vessel &v, MolGraph graph, double yield) {
  change(identify(v, graph), yield);
}
bool Transformation::balanced(const Vessel &v) const {
  FormulaBalance sum;
  for (const auto &[c, nu] : changes) {
    if (c.id != no_species)
      sum.add(v.mol.registry()[c.id], nu);
    else {
      const auto &g = c.molecule->graph;
      for (int i = 0; i < g.count; ++i) {
        const Atom &a = g.atoms[i];
        sum.atoms[string(symbol(a.z))] += nu;
        sum.atoms["H"] += nu * a.hydrogens;
        sum.charge += nu * a.charge;
      }
    }
  }
  return sum.balanced();
}
namespace {
int substituents(const MolGraph &g, int i, int exclude = none) {
  int count = 0;
  for (int j = 0; j < g.atoms[i].degree; ++j) {
    const int n = g.neighbor(i, j);
    if (n != exclude && g.atoms[n].z == 6)
      ++count;
  }
  return count;
}
void inferHydrogen(MolGraph &g, int i, bool planar = false) {
  auto &a = g.atoms[i];
  if (planar)
    a.parity = 0;
  if (a.parity) {
    // Explicit bracket H must follow any change in the number of bonds.
    a.hydrogens = uint8_t(4 - a.degree);
  } else {
    a.bracket = false;
    a.hydrogens = 0;
  }
}
int insert(MolGraph &g, string_view smiles) {
  return g.append(parseSmiles(smiles));
}
void halide(const Vessel &v, Transformation &t, int z) {
  t.named(v, symbol(z), 1);
}
class Rewriter {
  const Vessel &v;
  const Conditions env;
  vector<Compound> feed;
  vector<Transformation> plans;
  Transformation make(const Pathway &p, const Compound &substrate, RateFactors f = {}) const {
    Transformation t{&p, substrate, p.rate(env, v, substrate.moles, f), {}};
    t.change(substrate, -1);
    return t;
  }
  void offer(Transformation t) {
    if (t.rate <= 0)
      return;
    bool produced = false;
    for (const auto &c : t.changes) {
      if (c.coefficient < 0 && c.component.moles <= 1e-16)
        return;
      if (c.coefficient > 0)
        produced = true;
    }
    if (!produced)
      return;
    if (!t.balanced(v))
      throw logic_error("unbalanced organic pathway " + t.path->id);
    plans.push_back(move(t));
  }
  bool is(const Compound &c, string_view id) const {
    return c.id != no_species && v.mol.registry()[c.id].name == id;
  }
  string_view agent(const Pathway &p) const {
    return p.agent == no_species ? string_view{} : string_view(v.mol.registry()[p.agent].name);
  }
  // Neutral proton donors. Water takes precedence over an alcohol solvent.
  struct Donor {
    Compound compound;
    int oxygen;
  };
  vector<Donor> donors() const {
    if (v.get("H2O") > 1e-12)
      return {{component(v, v.mol.registry().require("H2O")), none}};
    vector<Donor> list;
    for (const auto &item : feed)
      for (const auto &site : item.molecule->sites) {
        const auto &a = item.molecule->graph.atoms[site.center];
        if ((site.group == Group::Alcohol || site.group == Group::Phenol) && a.hydrogens)
          list.push_back({item, site.center});
        if (site.group == Group::Acid && item.molecule->graph.atoms[site.extra].hydrogens)
          list.push_back({item, site.extra});
      }
    return list;
  }
  void quench(const Pathway &p, const Compound &substrate, const FunctionalSite *site) {
    for (const auto &donor : donors()) {
      auto t = make(p, substrate);
      const bool water = donor.oxygen == none;
      if (site) {
        const auto &g = substrate.molecule->graph;
        const int z = g.atoms[site->extra].z;
        auto product = g;
        product.disconnect(site->center, site->partner);
        inferHydrogen(product, site->center);
        t.product(v, product.subset(product.fragment(site->center)));
        t.change(donor.compound, -1);
        if (water) {
          t.named(v, "Mg", 1);
          t.named(v, "OH", 1);
          halide(v, t, z);
        } else {
          auto alkoxide = donor.compound.molecule->graph;
          int mg = alkoxide.add(12);
          alkoxide.connect(donor.oxygen, mg);
          alkoxide.connect(mg, alkoxide.add(z));
          inferHydrogen(alkoxide, donor.oxygen);
          t.product(v, alkoxide);
        }
      } else {
        t.change(donor.compound, -4);
        t.named(v, "H2", 4);
        if (water) {
          t.named(v, "Li", 1);
          t.named(v, "OH", 1);
          t.named(v, "algel", 1);
        } else {
          t.named(v, "Li", 1);
          t.named(v, "Al", 1);
          MolGraph g = donor.compound.molecule->graph;
          g.atoms[donor.oxygen].charge = -1;
          inferHydrogen(g, donor.oxygen);
          t.product(v, g, 4);
        }
      }
      offer(move(t));
    }
  }
  void substitution(const Pathway &p, const Compound &s, const FunctionalSite &site) {
    const Molecule &m = *s.molecule;
    const int center = site.center, leaving = site.partner;
    const int type = substituents(m.graph, center), z = m.graph.atoms[leaving].z;
    const bool stabilized = m.find(Group::Benzylic, center) || m.find(Group::Allylic, center);
    const bool ionization = p.graph_template == "SN1";
    const auto nu = agent(p);
    if (z == 9 || (ionization && type < 2 && !stabilized) || (!ionization && type >= 3) ||
        (z == 53 && nu == "I"))
      return;
    RateFactors f;
    f.electronic = z == 53 ? 2. : z == 35 ? 1. : .27;
    f.substrate_shift = stabilized ? -4800 : ionization && type == 3 ? -3200 : 0;
    f.steric = ionization ? 1. : type == 2 ? .5 : 1.6;
    f.solvent_shift = ionization                       ? ((env.solvents & polar_aprotic) ? 7200. : -2500.)
                      : (env.solvents & polar_aprotic) ? -2700
                      : (env.solvents & polar_protic)  ? 5300
                                                       : 1300;
    if (nu == "tBuOK")
      f.steric *= .12;
    auto substitute = [&](const Donor *donor) {
      auto t = make(p, s, f);
      MolGraph g = m.graph;
      int n = none;
      if (donor) {
        t.change(donor->compound, -1);
        t.named(v, "H", 1);
        if (donor->oxygen == none)
          n = g.add(8);
        else {
          n = g.append(donor->compound.molecule->graph) + donor->oxygen;
          inferHydrogen(g, n);
        }
      } else {
        t.named(v, nu, -1);
        if (nu == "OH")
          n = g.add(8);
        else if (nu == "I")
          n = g.add(53);
        else if (nu == "NaOEt") {
          n = insert(g, "OCC");
          t.named(v, "Na", 1);
        } else if (nu == "tBuOK") {
          n = insert(g, "OC(C)(C)C");
          t.named(v, "K", 1);
        } else
          return;
      }
      g.substitute(center, leaving, n);
      halide(v, t, z);
      // The leaving edge retains its local position. Invert for backside
      // attack or split equally between the faces of a planar intermediate.
      if (ionization && g.atoms[center].degree >= 3) {
        auto &a = g.atoms[center];
        a.parity = 1;
        a.bracket = true;
        const auto stereo = stereochemistry(g);
        if (any_of(stereo.begin(), stereo.end(), [&](Stereo label) { return label.atom == center; })) {
          t.product(v, g.subset(g.fragment(center)), .5);
          a.parity = -1;
          t.product(v, g.subset(g.fragment(center)), .5);
        } else {
          inferHydrogen(g, center, true);
          t.product(v, g.subset(g.fragment(center)));
        }
      } else {
        g.atoms[center].parity = int8_t(-g.atoms[center].parity);
        t.product(v, g.subset(g.fragment(center)));
      }
      offer(move(t));
    };
    if (ionization) {
      for (const auto &d : donors())
        if (!d.compound.same(s))
          substitute(&d);
    } else
      substitute(nullptr);
  }
  void elimination(const Pathway &p, const Compound &s, const FunctionalSite &site) {
    const auto &m = *s.molecule;
    const auto &g = m.graph;
    const int center = site.center, leaving = site.partner, z = g.atoms[leaving].z;
    const bool e1 = p.graph_template == "E1";
    const int degree = substituents(g, center);
    if (z == 9 || (e1 && degree < 2 && !m.find(Group::Benzylic, center)))
      return;
    const auto base = agent(p);
    const bool bulky = base == "tBuOK" || base == "LDA";
    for (int j = 0; j < g.atoms[center].degree; ++j) {
      const int beta = g.neighbor(center, j);
      const Atom &b = g.atoms[beta];
      if (b.z != 6 || !b.hydrogens || b.aromatic || b.degree + b.hydrogens != 4)
        continue;
      RateFactors f;
      const int substitution = substituents(g, beta, center);
      f.substrate_shift = (bulky ? 4800. : -4400.) * substitution;
      f.steric = e1 ? 1 : chairDistribution(m, center, leaving, beta, env.temp_c).trans_diaxial_probability;
      f.electronic = (degree == 3 ? 2. : degree == 2 ? 1. : .12) * (z == 17 ? .34 : 1.);
      if (!e1 && !bulky && (env.solvents & polar_aprotic))
        f.solvent_shift = 1300;
      auto t = make(p, s, f);
      if (t.rate == 0)
        continue;
      MolGraph alkene = g;
      alkene.disconnect(center, leaving);
      alkene.setOrder(center, beta, double_bond);
      inferHydrogen(alkene, center, true);
      inferHydrogen(alkene, beta, true);
      t.product(v, alkene.subset(alkene.fragment(center)));
      halide(v, t, z);
      if (e1)
        t.named(v, "H", 1);
      else {
        t.named(v, base, -1);
        if (base == "OH")
          t.named(v, "H2O", 1);
        else if (base == "NaOEt") {
          t.named(v, "Na", 1);
          t.named(v, "EtOH", 1);
        } else if (base == "tBuOK") {
          t.named(v, "K", 1);
          t.named(v, "tert-butanol", 1);
        } else if (base == "LDA") {
          t.named(v, "Li", 1);
          t.named(v, "diisopropylamine", 1);
        } else
          continue;
      }
      offer(move(t));
    }
  }

  void addition(const Pathway &p, const Compound &s, const FunctionalSite &site) {
    auto g = s.molecule->graph;
    int a = site.center, b = site.partner;
    // Prefer the more substituted site for the electrophilic path. In the
    // radical path Br attaches so the *other* carbon carries the stable radical.
    if (substituents(g, a) < substituents(g, b))
      swap(a, b);
    if (p.graph_template == "Kharasch")
      swap(a, b);
    g.setOrder(a, b, single);
    for (int i : {a, b}) {
      inferHydrogen(g, i, true);
      for (int j = 0; j < g.atoms[i].degree; ++j)
        g.bonds[g.atoms[i].edges[j]].direction = 0;
    }
    g.connect(a, g.add(35));
    auto t = make(p, s);
    t.named(v, "HBr", -1);
    t.product(v, g);
    offer(move(t));
  }
  void oxidant(Transformation &t, double oxygen) const {
    // Reduction of permanganate to MnO2 in a neutral/basic medium,
    // normalized to one oxygen atom equivalent (two transferred electrons).
    t.named(v, "MnO4", -2 * oxygen / 3);
    t.named(v, "H2O", -oxygen / 3);
    t.named(v, "MnO2", 2 * oxygen / 3);
    t.named(v, "OH", 2 * oxygen / 3);
  }
  void oxidizeAlcohol(const Pathway &p, const Compound &s, const FunctionalSite &site) {
    const bool manganese = p.graph_template == "Mn-alcohol";
    MolGraph g = s.molecule->graph;
    const int o = site.center, c = site.partner;
    if (!g.atoms[o].hydrogens || !g.atoms[c].hydrogens)
      return;
    const bool acid = (p.graph_template != "PCC" && g.atoms[c].hydrogens >= 2);
    auto t = make(p, s);
    g.setOrder(c, o, double_bond);
    inferHydrogen(g, c, true);
    inferHydrogen(g, o);
    if (acid)
      g.connect(c, g.add(8));
    t.product(v, g);
    if (manganese) {
      oxidant(t, acid ? 2 : 1);
      t.named(v, "H2O", 1);
    } else {
      // PCCred represents the two-electron/two-proton reduced pool.
      t.named(v, "PCC", acid ? -2 : -1);
      t.named(v, "PCCred", acid ? 2 : 1);
      if (acid)
        t.named(v, "H2O", -1);
    }
    offer(move(t));
  }
  void permanganate(const Pathway &p, const Compound &s, const FunctionalSite &site) {
    MolGraph g = s.molecule->graph;
    const int a = site.center, b = site.partner;
    auto t = make(p, s);
    if (p.graph_template == "Mn-diol") {
      if (!v.aqueous || v.get("MnO4") / v.aqueous > .25)
        return;
      g.setOrder(a, b, single);
      for (int i : {a, b}) {
        inferHydrogen(g, i, true);
        g.connect(i, g.add(8));
      }
      oxidant(t, 1);
      t.named(v, "H2O", -1);
      t.product(v, g);
    } else {
      g.disconnect(a, b);
      int oxygen = 0;
      uint64_t processed = 0;
      for (int i : {a, b}) {
        const int h = g.atoms[i].hydrogens;
        oxygen += 1 + h;
        if (h == 2) {
          t.named(v, "CO2", 1);
          t.named(v, "H2O", 1);
          continue;
        }
        inferHydrogen(g, i, true);
        g.connect(i, g.add(8), double_bond);
        if (h)
          g.connect(i, g.add(8));
      }
      // A cyclic double bond gives a single opened chain, not two copies.
      for (int i : {a, b})
        if (g.atoms[i].degree && !(processed & (uint64_t{1} << i))) {
          const auto fragment = g.fragment(i);
          t.product(v, g.subset(fragment));
          processed |= fragment;
        }
      oxidant(t, oxygen);
    }
    offer(move(t));
  }
  void protect(const Pathway &p, const Compound &s, const FunctionalSite &site) {
    const bool boc = p.graph_template == "Boc";
    if (v.get(boc ? "TFA" : "TBAF") > 1e-12)
      return;
    const int center = site.center;
    auto g = s.molecule->graph;
    if (!g.atoms[center].hydrogens || g.atoms[center].charge)
      return;
    auto t = make(p, s);
    if (boc) {
      const int carbon = insert(g, "C(=O)OC(C)(C)C");
      g.connect(center, carbon);
      t.named(v, "Boc2O", -1);
      t.named(v, "CO2", 1);
      t.named(v, "tert-butanol", 1);
    } else {
      const int silicon = insert(g, "[Si](C)(C)C(C)(C)C");
      g.connect(center, silicon);
      t.named(v, "TBSCl", -1);
      t.named(v, "H", 1);
      t.named(v, "Cl", 1);
    }
    inferHydrogen(g, center);
    t.product(v, g);
    offer(move(t));
  }
  void deprotect(const Pathway &p, const Compound &s, const FunctionalSite &site) {
    const bool boc = p.graph_template == "deBoc";
    auto g = s.molecule->graph;
    auto t = make(p, s);
    g.disconnect(site.center, site.partner);
    inferHydrogen(g, site.center);
    t.product(v, g.subset(g.fragment(site.center)));
    if (boc) {
      t.named(v, "CO2", 1);
      t.product(v, parseSmiles("C=C(C)C"));
    } else {
      g.connect(site.partner, g.add(9));
      t.product(v, g.subset(g.fragment(site.partner)));
      t.named(v, "TBAF", -1);
      t.named(v, "TBAOH", 1);
    }
    offer(move(t));
  }
  void condense(const Pathway &p, const Compound &acid, const FunctionalSite &site) {
    if (is(acid, "TFA") || !acid.molecule->graph.atoms[site.extra].hydrogens)
      return;
    const bool dcc = p.graph_template == "DCC";
    for (const auto &nucleophile : feed) {
      if (nucleophile.same(acid))
        continue;
      for (const auto &other : nucleophile.molecule->sites) {
        if (other.group != (dcc ? Group::Amine : Group::Alcohol))
          continue;
        auto &n = nucleophile.molecule->graph.atoms[other.center];
        if (!n.hydrogens || n.charge)
          continue;
        auto g = acid.molecule->graph;
        if (g.count + nucleophile.molecule->graph.count > max_atoms)
          continue;
        const int link = g.append(nucleophile.molecule->graph) + other.center;
        g.substitute(site.center, site.extra, link);
        inferHydrogen(g, link);
        auto t = make(p, acid);
        t.change(nucleophile, -1);
        t.product(v, g.subset(g.fragment(site.center)));
        if (dcc) {
          t.named(v, "DCC", -1);
          t.named(v, "DCU", 1);
        } else
          t.named(v, "H2O", 1);
        offer(move(t));
      }
    }
  }
  void hydrolyze(const Pathway &p, const Compound &s, const FunctionalSite &site) {
    auto g = s.molecule->graph;
    const int co = site.center, bridge = site.extra;
    const int alkyl = g.neighbor(bridge, g.neighbor(bridge, 0) == co ? 1 : 0);
    RateFactors factors;
    factors.steric = chairDistribution(*s.molecule, alkyl, bridge, none, env.temp_c).steric_factor;
    auto t = make(p, s, factors);
    g.disconnect(co, bridge);
    inferHydrogen(g, bridge);
    const int oxygen = g.add(8, -1);
    g.connect(co, oxygen);
    t.named(v, "OH", -1);
    const auto carboxylate = g.fragment(co);
    // The acetate ledger uses analytical acid plus its historical H deficit.
    if (substituents(g, co) == 1 && popcount(carboxylate) == 4 && g.atoms[co].degree == 3) {
      t.named(v, "Ac", 1);
      t.named(v, "boundAc", 1);
    } else
      t.product(v, g.subset(carboxylate));
    if (!(carboxylate & (uint64_t{1} << bridge)))
      t.product(v, g.subset(g.fragment(bridge)));
    offer(move(t));
  }
  void enumerate(const Pathway &p, const Compound &s) {
    if (s.moles <= 1e-16 || !p.when.matches(env, v, s.moles))
      return;
    const auto &key = p.graph_template;
    for (const auto &site : s.molecule->sites) {
      switch (site.group) {
      case Group::Grignard:
        if (key == "Grignard")
          quench(p, s, &site);
        break;
      case Group::AlkylHalide:
        if (is(s, "DCM") || is(s, "chloroform"))
          break;
        if (key == "SN1" || key == "SN2")
          substitution(p, s, site);
        else if (key == "E1" || key == "E2")
          elimination(p, s, site);
        break;
      case Group::Alkene:
        if (key == "Markovnikov" || key == "Kharasch")
          addition(p, s, site);
        if (key == "Mn-diol" || key == "Mn-cleave")
          permanganate(p, s, site);
        break;
      case Group::Alcohol:
        if (key == "PCC" || key == "PCC-wet" || key == "Mn-alcohol")
          oxidizeAlcohol(p, s, site);
        if (key == "TBS")
          protect(p, s, site);
        break;
      case Group::Amine:
        if (key == "Boc")
          protect(p, s, site);
        break;
      case Group::TBS:
        if (key == "deTBS")
          deprotect(p, s, site);
        break;
      case Group::Boc:
        if (key == "deBoc")
          deprotect(p, s, site);
        break;
      case Group::Acid:
        if (key == "DCC" || key == "Fischer")
          condense(p, s, site);
        break;
      case Group::Ester:
        if (key == "saponify")
          hydrolyze(p, s, site);
        break;
      default:
        break;
      }
    }
  }

public:
  Rewriter(const Vessel &vessel) : v(vessel), env(conditions(v)), feed(mixture(v)) {
    for (auto &c : feed)
      if (is(c, "Ac"))
        c.moles = component(v, c.id).moles;
  }
  vector<Transformation> run(bool immediate) {
    for (const auto &p : v.data().reactions) {
      if (p.stage != Stage::organic || (immediate && !p.immediate))
        continue;
      if (p.agent != no_species && v.get(p.agent) <= 1e-16)
        continue;
      if (p.graph_template == "LiAlH4") {
        if (p.when.matches(env, v, v.get(p.agent)))
          quench(p, component(v, p.agent), nullptr);
      } else
        for (const auto &substrate : feed)
          enumerate(p, substrate);
    }
    return move(plans);
  }
};
} // namespace

vector<Transformation> pathways(const Vessel &v, bool immediate_only) {
  bool active = !v.products.empty() || v.get("LiAlH4") > 1e-16;
  if (!active)
    for (auto id : v.mol.ids()) {
      if (v.get(id) > 1e-16 && v.mol.registry()[id].molecule) {
        active = true;
        break;
      }
    }
  if (!active)
    return {};
  return Rewriter(v).run(immediate_only);
}
void reactOrganic(Vessel &v, double seconds) {
  auto plans = pathways(v, seconds == 0);
  if (plans.empty())
    return;
  // First solve all pathways on one frozen inventory. Exclusive, faster
  // chemistry (quenching, radical initiation) suppresses lower priorities.
  for (auto &t : plans) {
    double total = 0;
    int priority = t.path->priority;
    for (const auto &other : plans)
      if (t.substrate.same(other.substrate)) {
        priority = max(priority, other.path->priority);
        if (t.path->priority == other.path->priority)
          total += other.rate;
      }
    if (t.path->priority != priority)
      continue;
    t.extent = t.path->immediate ? t.substrate.moles * t.rate / total
                                 : competitiveExtent(t.substrate.moles, t.rate, total, seconds);
  }
  vector<double> actual;
  for (const auto &t : plans) {
    double allocation = 1;
    for (const auto &c : t.changes)
      if (c.coefficient < 0) {
        double demand = 0;
        for (const auto &competitor : plans)
          for (const auto &d : competitor.changes)
            if (d.coefficient < 0 && d.component.same(c.component))
              demand -= competitor.extent * d.coefficient;
        if (demand > 0)
          allocation = min(allocation, c.component.moles / demand);
      }
    actual.push_back(t.extent * allocation);
  }
  const double volume = liquidVolume(v);
  for (size_t i = 0; i < plans.size(); ++i) {
    const auto &t = plans[i];
    const double x = actual[i];
    if (x <= 1e-16)
      continue;
    for (const auto &[c, nu] : t.changes) {
      addAmount(v, c, nu * x);
      if (nu <= 0 || c.id == no_species)
        continue;
      const auto &sp = v.mol.registry()[c.id];
      if (sp.phase != Phase::gas)
        continue;
      for (size_t j = 0; j < size(gases); ++j)
        if (gases[j].product == sp.name) {
          v.headspace[j] += nu * x;
          Chemistry{v}.emit(nu * x, gases[j].hazards, gases[j].rgb);
        }
    }
    v.temp += x * t.path->heat / v.capacity;
    v.hazard |= t.path->hazard;
    if (t.path->graph_template == "Grignard")
      Chemistry{v}.emit(x, CHEM_FLAMMABLE);
    v.record(t.path->equation);
  }
  // Reaction volumes are additive to first order. An immiscible product
  // takes its volume out of the homogeneous phase and vice versa.
  v.aqueous = max(0., volume - organicVolume(v));
}
} // namespace chem::organic
