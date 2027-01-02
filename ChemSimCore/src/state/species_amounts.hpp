#pragma once
#include "catalog/catalog_loader.hpp"
#include <algorithm>
#include <iterator>
#include <utility>

// Direct indexing for solvers. The much smaller active list preserves the
// old lexicographic order for assays, discovery text and serialization.
class SpeciesAmounts {
  std::shared_ptr<const ChemCatalog> catalog;
  std::vector<double> values;
  std::vector<SpeciesId> active;
  uint64_t revision = 0;
public:
  explicit SpeciesAmounts(std::shared_ptr<const ChemCatalog> data)
      : catalog(std::move(data)), values(catalog->species.size()) {}
  const ChemCatalog& data() const { return *catalog; }
  const SpeciesRegistry& registry() const { return catalog->species; }
  std::span<const SpeciesId> ids() const { return active; }
  uint64_t version() const { return revision; }
  void compact() {
    // Keep the solvent slot of an anhydrous liquid. Evaporation and
    // hydration address that slot even when it is initially empty.
    const auto water=registry().require("H2O");
    std::erase_if(active,[&](auto id){return id!=water && values[id]==0;});
  }
  double get(SpeciesId id) const { return id==no_species ? 0 : values.at(id); }
  double get(std::string_view name) const { return get(registry().find(name)); }
  double& operator[](SpeciesId id) {
    ++revision;
    auto& value = values.at(id);
    if (value==0) {
      auto less = [&](SpeciesId a, SpeciesId b){return registry()[a].name < registry()[b].name;};
      auto it = std::lower_bound(active.begin(), active.end(), id, less);
      if (it==active.end() || *it!=id) active.insert(it,id);
    }
    return value;
  }
  double& operator[](std::string_view name) { return (*this)[registry().require(name)]; }
  double& at(std::string_view name) {
    ++revision;
    return values.at(registry().require(name));
  }
  struct Iterator {
    using iterator_category = std::forward_iterator_tag;
    using difference_type = std::ptrdiff_t;
    using value_type = std::pair<const std::string&,double>;
    using reference = value_type;
    using pointer = void;
    const SpeciesAmounts* mol;
    size_t index;
    bool operator==(const Iterator&) const = default;
    Iterator& operator++() { ++index; return *this; }
    Iterator operator++(int) { auto old=*this; ++index; return old; }
    value_type operator*() const {
      const auto id = mol->active[index];
      return {mol->registry()[id].name,mol->values[id]};
    }
  };
  Iterator begin() const { return {this,0}; }
  Iterator end() const { return {this,active.size()}; }
  bool operator==(const SpeciesAmounts& rhs) const {
    return active.size()==rhs.active.size() && std::equal(begin(),end(),rhs.begin());
  }
};
