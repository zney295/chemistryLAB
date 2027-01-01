export const ascii = value => value.replace(/[₀-₉]/g, digit => '₀₁₂₃₄₅₆₇₈₉'.indexOf(digit));
export function gcd(a, b) { return b ? gcd(b, a % b) : a; }
const part = (ion, count) => `${ion.polyatomic && count > 1 ? `(${ascii(ion.formula)})` : ascii(ion.formula)}${count > 1 ? count : ''}`;

export function buildIonMatrix(source) {
  const model = source.matrix2D;
  if (!model || model.rowAxis !== 'anionId' || model.columnAxis !== 'cationId') throw new Error('Missing canonical anion × cation 2D contract');
  if (source.ions.some(i => !Number.isSafeInteger(i.charge) || !i.charge)) throw new Error('Invalid ionic charge');
  const cations = source.ions.filter(ion => ion.charge > 0);
  const anions = source.ions.filter(ion => ion.charge < 0);
  const annotations = new Map(model.cells.map(cell => [`${cell.cationId}|${cell.anionId}`, cell]));
  const overrides = new Map(source.overrides.map(item => [item.coordinate, item]));
  const exclusions = new Map(source.exclusions.map(item => [item.coordinate, item]));
  const cells = anions.flatMap(anion => cations.map(cation => {
    const coordinate = `${cation.id}|${anion.id}`;
    const divisor = gcd(cation.charge, -anion.charge);
    const cationCount = -anion.charge / divisor;
    const anionCount = cation.charge / divisor;
    const annotation = annotations.get(coordinate);
    const propertyRecord = overrides.get(coordinate) ?? null;
    const exception = exclusions.get(coordinate);
    return {
      anionId: anion.id, cationId: cation.id, coordinate,
      formula: exception ? null : propertyRecord?.formula ? ascii(propertyRecord.formula) : part(cation, cationCount) + part(anion, anionCount),
      cationCount, anionCount,
      status: exception ? 'excluded' : annotation?.status ?? model.defaultStatus,
      conditionIds: annotation?.conditionIds ?? model.defaultConditionIds,
      evidenceIds: annotation?.evidenceIds ?? model.defaultEvidenceIds,
      notes: annotation?.notes ?? 'Formal charge-balanced composition; existence, stability and reaction feasibility have not been established for this cell.',
      exceptionReason: exception?.reason ?? null,
      propertyReviewStatus: propertyRecord ? 'propertyReviewed' : 'heuristic',
      authorizesReaction: false,
      propertyRecord
    };
  }));
  return { cations, anions, cells };
}

const subscript = value => value.replace(/[0-9]/g, digit => '₀₁₂₃₄₅₆₇₈₉'[digit]);

// Count the displayed formula independently of how its ion ratio was derived.
export function atomCounts(formula) {
  const value = ascii(formula);
  let position = 0;
  function group(nested) {
    const atoms = {};
    while (position < value.length && value[position] !== ')') {
      let part;
      if (value[position] === '(') {
        position++;
        part = group(true);
        if (value[position++] !== ')') throw new Error('Missing closing parenthesis: ' + formula);
      } else {
        const symbol = /^[A-Z][a-z]?/.exec(value.slice(position))?.[0];
        if (!symbol) throw new Error('Invalid element: ' + formula);
        part = { [symbol]: 1 };
        position += symbol.length;
      }
      const start = position;
      while (/\d/.test(value[position] ?? '')) position++;
      const count = start === position ? 1 : Number(value.slice(start, position));
      if (!Number.isSafeInteger(count) || count <= 0) throw new Error('Invalid subscript: ' + formula);
      for (const [symbol, amount] of Object.entries(part)) {
        atoms[symbol] = (atoms[symbol] ?? 0) + amount * count;
        if (!Number.isSafeInteger(atoms[symbol])) throw new Error('Invalid atom count: ' + formula);
      }
    }
    if (!Object.keys(atoms).length || (!nested && position !== value.length)) {
      throw new Error('Invalid formula group: ' + formula);
    }
    return atoms;
  }
  return group(false);
}

export function ionLabel(ion) {
  const magnitude = Math.abs(ion.charge);
  const charge = magnitude === 1 ? '' : String(magnitude).replace(/\d/g, digit => '⁰¹²³⁴⁵⁶⁷⁸⁹'[digit]);
  return subscript(ion.formula) + charge + (ion.charge > 0 ? '⁺' : '⁻');
}

// These are the game's legacy property heuristics, separate from evidence in matrix2D.
function familyFor(cation, anion) {
  if (cation.id === "hydrogen") {
    return anion.id === "oxide" || anion.id === "hydroxide" ? "Molecular" : "Acid";
  }
  if (cation.id === "ammonium") return "AmmoniumSalt";
  if (anion.id === "oxide") return "MetalOxide";
  if (anion.id === "hydroxide") return "Hydroxide";
  return anion.oxygenCount > 0 ? "OxySalt" : "BinarySalt";
}

function estimateSolubility(cation, anion) {
  if (cation.id === "hydrogen") return "Soluble";
  if (["lithium", "sodium", "potassium", "ammonium"].includes(cation.id)) {
    return anion.id === "oxide" ? "ReactsWithWater" : "Soluble";
  }
  if (["nitrate", "nitrite", "acetate", "chlorate", "hypochlorite", "bicarbonate", "dichromate"].includes(anion.id)) {
    return "Soluble";
  }
  if (["chloride", "bromide", "iodide"].includes(anion.id)) {
    return cation.id === "silver" || cation.id.startsWith("lead-") ? "Insoluble" : "Soluble";
  }
  if (anion.id === "sulfate") {
    if (cation.id === "barium" || cation.id.startsWith("lead-")) return "Insoluble";
    return cation.id === "calcium" ? "SlightlySoluble" : "Soluble";
  }
  if (anion.id === "hydroxide") {
    if (cation.id === "barium") return "Soluble";
    return cation.id === "calcium" ? "SlightlySoluble" : "Insoluble";
  }
  if (anion.id === "oxide") {
    return ["calcium", "barium"].includes(cation.id) ? "ReactsWithWater" : "Insoluble";
  }
  if (["carbonate", "phosphate", "sulfide", "silicate", "chromate"].includes(anion.id)) {
    return "Insoluble";
  }
  return "Unknown";
}

function estimatePhase(cation, anion) {
  if (cation.id === "hydrogen" && anion.id === "sulfide") return "Gas";
  if (cation.id === "hydrogen") return "Liquid";
  return "Solid";
}

function estimateHazards(cation, anion, family, solubility) {
  const hazards = [...(cation.hazards || []), ...(anion.hazards || [])];
  if (family === "Acid" || (family === "Hydroxide" && solubility === "Soluble")) {
    hazards.push("corrosive");
  }
  if (family === "Acid" && ["carbonate", "sulfide", "nitrite", "hypochlorite"].includes(anion.id)) {
    hazards.push("gas-release-potential");
  }
  return hazards;
}


function properties(override, phase, solubility, colour, hazards) {
  // Preserve the catalogue label for details while grouping aqueous solutions with liquids.
  const state = override?.phase || phase;
  return {
    phase: state,
    phaseGroup: state === 'Aqueous' ? 'Liquid' : state,
    solubility: override?.solubility || solubility,
    colour: override?.colour || colour,
    hazards: [...new Set([...hazards, ...(override?.hazards ?? [])])],
    confidence: override?.confidence ?? 'RuleDerived'
  };
}

export function buildProjection(source) {
  const { cations, anions, cells } = buildIonMatrix(source);
  const activity = new Map(source.elements.map(element => [element.symbol, element.activityRank]));
  // Each cation group occupies one column, even when multiple charges are listed.
  cations.sort((a, b) => a.charge - b.charge ||
    (activity.get(b.elementSymbol) ?? -Infinity) - (activity.get(a.elementSymbol) ?? -Infinity));
  const groups = [...new Set(cations.map(c => subscript(c.formula)))];
  anions.sort((a, b) => b.charge - a.charge || a.oxygenCount - b.oxygenCount);
  const ions = new Map(source.ions.map(ion => [ion.id, ion]));
  const elements = [...source.elements].sort((a, b) => b.activityRank - a.activityRank);
  const oxide = ions.get('oxide');
  if (oxide?.charge !== -2) throw new Error('Missing O²⁻ reference');
  const ionicRows = anions.filter(a => a !== oxide);
  if (elements.some(e => !e.oxidationStates.every(Number.isSafeInteger))) throw new Error('Invalid oxidation state');
  const oxygenRows = [...new Set(elements.flatMap(e => e.oxidationStates).filter(n => n > 0)
    .map(n => n / gcd(n, -oxide.charge)))].sort((a, b) => a - b);
  const overrides = new Map(source.overrides.map(row => [row.coordinate, row]));
  const exclusions = new Map(source.exclusions.map(row => [row.coordinate, row.reason]));
  const points = [];
  const pairedOxides = new Map();

  for (const cell of cells) {
    const cation = ions.get(cell.cationId);
    const anion = ions.get(cell.anionId);
    const family = familyFor(cation, anion);
    const solubility = estimateSolubility(cation, anion);
    const colour = anion.colour.toUpperCase() === '#ECECE8' ? cation.colour : anion.colour;
    const x = groups.indexOf(subscript(cation.formula));
    const y = anion === oxide ? 0 : ionicRows.indexOf(anion);
    const oxygenCount = cation.oxygenCount * cell.cationCount + anion.oxygenCount * cell.anionCount;
    const record = {
      ...cell, x, y, z: cation.charge, oxygenCount, family, cation, anion,
      registry: anion === oxide ? 'oxidePairs' : 'ions',
      formula: cell.formula && subscript(cell.formula),
      name: cation.name + ' / ' + anion.name,
      positive: cation.charge, negative: anion.charge,
      xLabel: ionLabel(cation), yLabel: ionLabel(anion)
    };
    if (cell.formula) {
      record.molarMass = cation.molarMass * cell.cationCount + anion.molarMass * cell.anionCount;
      Object.assign(record, properties(cell.propertyRecord, estimatePhase(cation, anion), solubility,
        colour, estimateHazards(cation, anion, family, solubility)));
      record.waterGroup = record.formula === 'H₂O' ? 'Solvent' : record.solubility;
      if (anion === oxide) pairedOxides.set(record.formula, record.waterGroup);
    }
    points.push(record);
  }

  for (const [x, element] of elements.entries()) {
    for (const positive of element.oxidationStates) {
      if (positive <= 0) continue;
      const coordinate = `oxide:${element.symbol}:${positive}`;
      const divisor = gcd(positive, -oxide.charge);
      const cationCount = -oxide.charge / divisor;
      const oxygenCount = positive / divisor;
      const propertyRecord = overrides.get(coordinate);
      const exceptionReason = exclusions.get(coordinate);
      const metal = element.axis === 'Metal';
      const record = {
        coordinate, x, y: oxygenRows.indexOf(oxygenCount), z: positive, oxygenCount,
        registry: 'oxides', isOxideRoute: true,
        family: metal ? 'MetalOxide' : 'NonmetalOxide',
        name: `${element.name} oxide (+${positive})`, xLabel: element.symbol, yLabel: '+' + positive,
        cationCount, anionCount: oxygenCount, positive, negative: oxide.charge,
        formula: null, propertyRecord, exceptionReason, authorizesReaction: false,
        status: exceptionReason ? 'excluded' : 'empiricalOxide'
      };
      if (!exceptionReason) {
        const empirical = element.symbol + (cationCount > 1 ? cationCount : '') + 'O' + (oxygenCount > 1 ? oxygenCount : '');
        record.formula = subscript(propertyRecord?.formula || empirical);
        record.molarMass = element.atomicMass * cationCount + 15.999 * oxygenCount;
        Object.assign(record, properties(propertyRecord, 'Solid', metal ? 'Insoluble' : 'ReactsWithWater',
          metal ? '#E3E2DB' : '#DDE7E8', []));
        // Preserve the legacy simulation field. Element type alone is too
        // broad to assign a water behaviour on the chart.
        record.waterGroup = propertyRecord?.solubility || pairedOxides.get(record.formula) || 'Unknown';
      }
      points.push(record);
    }
  }
  function grid(id, x, y) {
    const records = points.filter(p => p.registry === id);
    const max = Math.max(...records.map(p => p.z));
    const z = Array.from({ length: max }, (_, i) => '+' + (i + 1));
    const positions = new Set();
    for (const p of records) {
      const key = [p.x, p.y, p.z].join(',');
      if (!x[p.x] || !y[p.y] || !z[p.z - 1] || positions.has(key)) throw new Error('Invalid position ' + p.coordinate);
      positions.add(key);
    }
    return { records, x, y, z };
  }
  return { points, elements, groups, ionicRows, grids: {
    ions: grid('ions', groups, ionicRows.map(ionLabel)),
    oxides: grid('oxides', elements.map(e => e.symbol), oxygenRows.map(String)),
    oxidePairs: grid('oxidePairs', groups, [ionLabel(oxide)])
  } };
}
