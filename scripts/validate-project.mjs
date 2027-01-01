import assert from 'node:assert/strict';
import { readFileSync, existsSync } from 'node:fs';
import { execFileSync } from 'node:child_process';
import { resolve, dirname } from 'node:path';
import { exportMatrix, root, sourcePath, outputPath, ascii, gcd } from './export-matrix.mjs';
import { atomCounts, buildProjection, ionLabel } from '../docs/chemistry/compound-matrix-model.js';

const read = file => readFileSync(resolve(root, file), 'utf8').replace(/^\uFEFF/, '');
const files = execFileSync('git', ['ls-files', '--cached', '--others', '--exclude-standard', '-z'], { cwd: root, encoding: 'utf8' }).split('\0').filter(Boolean);
const unique = (items, key, name) => {
  const ids = items.map(key);
  assert(ids.every(id => typeof id === 'string' && id.length > 0), `${name}: empty ID`);
  assert.equal(new Set(ids).size, ids.length, `${name}: duplicate IDs`);
};
let jsonCount = 0, assetCount = 0, linkCount = 0;
for (const file of files) {
  if (file.endsWith('.json')) { JSON.parse(read(file)); jsonCount++; }
  if (file.startsWith('Assets/')) {
    if (file.endsWith('.meta')) assert(existsSync(resolve(root, file.slice(0, -5))), `Orphan metadata: ${file}`);
    else { assetCount++; assert(existsSync(resolve(root, `${file}.meta`)), `Missing metadata: ${file}`); }
    let parent = dirname(file);
    while (parent !== 'Assets' && parent !== '.') {
      assert(existsSync(resolve(root, `${parent}.meta`)), `Missing folder metadata: ${parent}`);
      parent = dirname(parent);
    }
  }
  if (file.endsWith('.md')) {
    for (const match of read(file).matchAll(/\[[^\]\n]*\]\(([^)\s]+)\)/g)) {
      const target = match[1].split('#')[0];
      if (!target || /^(https?:|app:|mailto:|\\)/.test(target)) continue;
      assert(existsSync(resolve(root, dirname(file), decodeURIComponent(target))), `Broken Markdown link: ${file} -> ${target}`);
      linkCount++;
    }
  }
}
const manifest = JSON.parse(read('Packages/manifest.json'));
const lock = JSON.parse(read('Packages/packages-lock.json'));
for (const [name, version] of Object.entries(manifest.dependencies)) assert.equal(lock.dependencies[name]?.version, version, `Package mismatch: ${name}`);

const raw = readFileSync(resolve(root, sourcePath), 'utf8');
const source = JSON.parse(raw);
const matrix = exportMatrix(raw);
unique(source.ions, i => i.id, 'ions');
unique(source.overrides, i => i.coordinate, 'overrides');
unique(source.exclusions, i => i.coordinate, 'exclusions');
unique(matrix.conditions, i => i.id, 'conditions');
unique(matrix.evidence, i => i.id, 'evidence');
unique(source.matrix2D.cells, i => `${i.cationId}|${i.anionId}`, 'annotations');
const ions = new Map(source.ions.map(i => [i.id, i]));
const conditions = new Set(matrix.conditions.map(i => i.id));
const evidence = new Set(matrix.evidence.map(i => i.id));
const excluded = new Map(source.exclusions.map(i => [i.coordinate, i.reason]));
assert.deepEqual(atomCounts('Ca₃(PO₄)₂'), { Ca: 3, P: 2, O: 8 });
assert.deepEqual(atomCounts('CH3COOH'), { C: 2, H: 4, O: 2 });
for (const invalid of ['()', 'Ca(OH', 'H0', 'Na)Cl']) assert.throws(() => atomCounts(invalid));
for (const ion of ions.values()) {
  assert(Number.isInteger(ion.charge) && ion.charge !== 0, `Invalid charge: ${ion.id}`);
  assert(Number.isFinite(ion.molarMass) && ion.molarMass > 0, `Invalid mass: ${ion.id}`);
  assert.equal(atomCounts(ion.formula).O ?? 0, ion.oxygenCount, `Oxygen count: ${ion.id}`);
}
for (const annotation of source.matrix2D.cells) {
  assert(ions.get(annotation.cationId)?.charge > 0 && ions.get(annotation.anionId)?.charge < 0, 'Invalid annotation ion IDs');
}
assert.equal(matrix.cells.length, matrix.cations.length * matrix.anions.length);
unique(matrix.cells, c => c.coordinate, 'cells');
for (const cell of matrix.cells) {
  const c = ions.get(cell.cationId), a = ions.get(cell.anionId);
  assert.equal(cell.cationCount * c.charge + cell.anionCount * a.charge, 0, `Charge: ${cell.coordinate}`);
  assert.equal(gcd(cell.cationCount, cell.anionCount), 1, `Ratio: ${cell.coordinate}`);
  assert(cell.cationCount > 0 && cell.anionCount > 0);
  assert(['formalComposition', 'literatureSupported', 'excluded', 'unsupported'].includes(cell.status), `Unknown status: ${cell.status}`);
  assert(cell.conditionIds.every(id => conditions.has(id)), `Condition reference: ${cell.coordinate}`);
  assert(cell.evidenceIds.every(id => evidence.has(id)), `Evidence reference: ${cell.coordinate}`);
  if (cell.status === 'literatureSupported') assert(cell.evidenceIds.length > 0, `Missing evidence: ${cell.coordinate}`);
  if (excluded.has(cell.coordinate)) {
    assert.equal(cell.status, 'excluded'); assert.equal(cell.formula, null); assert.equal(cell.exceptionReason, excluded.get(cell.coordinate));
  } else if (cell.propertyRecord?.formula) assert.equal(cell.formula, ascii(cell.propertyRecord.formula), 'Reviewed formula must prevail');
  if (cell.formula) {
    const expected = {};
    for (const [ion, count] of [[c, cell.cationCount], [a, cell.anionCount]]) for (const [element, amount] of Object.entries(atomCounts(ion.formula))) expected[element] = (expected[element] ?? 0) + count * amount;
    assert.deepEqual(atomCounts(cell.formula), expected, `Atom conservation: ${cell.coordinate}`);
  }
}
for (const [coordinate, formula, cationCount, anionCount] of [
  ['sodium|sulfate', 'Na2SO4', 2, 1], ['calcium|phosphate', 'Ca3(PO4)2', 3, 2],
  ['copper-two|hydroxide', 'Cu(OH)2', 1, 2], ['hydrogen|acetate', 'CH3COOH', 1, 1]
]) {
  const cell = matrix.cells.find(c => c.coordinate === coordinate);
  assert.deepEqual([cell.formula, cell.cationCount, cell.anionCount], [formula, cationCount, anionCount]);
}
assert.equal(matrix.cells.find(c => c.coordinate === 'ammonium|hydroxide').status, 'excluded');
assert.equal(matrix.cells.find(c => c.coordinate === 'silver|hydroxide').status, 'excluded');
assert(matrix.cells.every(c => !c.coordinate.startsWith('oxide:')));
assert.equal(read(outputPath), `${JSON.stringify(matrix, null, 2)}\n`, 'Stale matrix export');

const { points, elements, grids } = buildProjection(source);
const { coverage, projection3D } = JSON.parse(read('docs/chemistry/compound-generation-matrix.json'));
const accepted = points.filter(point => point.formula);
unique(points, point => point.coordinate, '3D keys');
unique(points, point => [point.registry, point.x, point.y, point.z].join(','), '3D positions');
for (const [id, grid] of Object.entries(grids)) {
  const contract = projection3D.grids[id];
  assert.equal(grid.records.filter(p => p.formula).length, contract.accepted);
  assert.equal(grid.records.filter(p => p.exceptionReason).length, contract.excluded);
}
assert.equal(grids.ions.x.length, 21);
assert.equal(grids.ions.y.length, 20);
const primary = accepted.filter(p => p.registry !== 'oxidePairs');
unique(primary, p => p.formula, 'primary formulas');
assert.equal(primary.length, coverage.legacyUniqueGeneratedFormulas);
assert.equal(projection3D.colourAndShape, 'waterGroup');
assert.deepEqual(projection3D.groupBy, ['waterGroup', 'phaseGroup', 'family']);
const waterByFormula = new Map();
for (const p of accepted) {
  for (const field of projection3D.groupBy) assert(p[field], p.coordinate + ' ' + field);
  assert.equal(p.phaseGroup, projection3D.phaseGroups[p.phase], p.coordinate);
  assert(Object.hasOwn(projection3D.waterGroups, p.waterGroup), p.coordinate);
  if (waterByFormula.has(p.formula)) assert.equal(p.waterGroup, waterByFormula.get(p.formula), p.coordinate);
  waterByFormula.set(p.formula, p.waterGroup);
  if (p.formula !== 'H₂O' && p.propertyRecord?.solubility) {
    assert.equal(p.waterGroup, p.propertyRecord.solubility, p.coordinate);
  }
}
for (const [formula, group] of Object.entries({
  'H₂O': 'Solvent', NaCl: 'Soluble', 'CaSO₄': 'SlightlySoluble', 'BaSO₄': 'Insoluble',
  'Na₂O': 'ReactsWithWater', 'SiO₂': 'Unknown'
})) assert.equal(waterByFormula.get(formula), group, formula);
const aqueous = accepted.find(p => p.formula === 'HCl');
assert.equal(aqueous.phase, 'Aqueous');
assert.equal(aqueous.phaseGroup, 'Liquid');
assert.equal(aqueous.family, 'Acid');
const iron = grids.ions.records.filter(p => p.anionId === 'chloride' && p.cation.elementSymbol === 'Fe');
assert.deepEqual(iron.map(p => [grids.ions.x[p.x], grids.ions.y[p.y], p.z, p.formula]),
  [['Fe', 'Cl⁻', 2, 'FeCl₂'], ['Fe', 'Cl⁻', 3, 'FeCl₃']]);
assert.equal(accepted.length, coverage.legacyAcceptedCompoundCoordinates);
assert.equal(new Set(accepted.map(point => point.formula)).size, coverage.legacyUniqueGeneratedFormulas);
assert.equal(accepted.filter(point => point.isOxideRoute).length, coverage.separateAcceptedOxideCoordinates);
assert.equal(accepted.filter(point => point.confidence === 'Reviewed').length, coverage.propertyReviewedOverrides);
assert.equal(points.length - accepted.length, excluded.size);
for (const p of points) {
  const key = p.coordinate;
  assert.equal(p.authorizesReaction, false, key);
  assert.equal(p.cationCount * p.positive + p.anionCount * p.negative, 0, key);
  assert.equal(gcd(p.cationCount, p.anionCount), 1, key);
  assert.equal(p.z, p.positive, key);
  const grid = grids[p.registry];
  assert.equal(grid.z[p.z - 1], '+' + p.positive, key);
  if (p.isOxideRoute) {
    const element = elements[p.x];
    assert.equal(p.registry, 'oxides');
    assert(element.oxidationStates.includes(p.z), key);
    assert.equal(grid.y[p.y], String(p.oxygenCount));
    assert.equal(key, `oxide:${element.symbol}:${p.z}`);
    if (p.formula) assert.deepEqual(atomCounts(p.formula), { [element.symbol]: p.cationCount, O: p.anionCount }, key);
  } else {
    assert.equal(p.registry, p.anionId === 'oxide' ? 'oxidePairs' : 'ions');
    assert.equal(ascii(grid.x[p.x]), ascii(p.cation.formula));
    assert.equal(p.z, p.cation.charge);
    assert.equal(grid.y[p.y], ionLabel(p.anion));
    assert.equal(key, `${p.cation.id}|${p.anion.id}`);
    if (p.formula) {
      const expected = {};
      for (const [ion, n] of [[p.cation, p.cationCount], [p.anion, p.anionCount]]) {
        for (const [element, count] of Object.entries(atomCounts(ion.formula))) {
          expected[element] = (expected[element] ?? 0) + n * count;
        }
      }
      assert.deepEqual(atomCounts(p.formula), expected, key);
    }
  }
  if (excluded.has(key)) {
    assert.equal(p.formula, null, key);
    assert.equal(p.exceptionReason, excluded.get(key), key);
    assert.equal(p.molarMass, undefined, key);
    assert.equal(p.waterGroup, undefined, key);
    assert.equal(p.phaseGroup, undefined, key);
  } else {
    assert(Number.isFinite(p.molarMass) && p.molarMass > 0, key);
    assert.equal(atomCounts(p.formula).O ?? 0, p.oxygenCount, key);
  }
}

const parityIndex = process.argv.indexOf('--unity-parity');
if (parityIndex >= 0) {
  const unity = JSON.parse(read(process.argv[parityIndex + 1]));
  const projection = cells => cells.map(c => ({ anionId: c.anionId, cationId: c.cationId, formula: c.formula || null, cationCount: c.cationCount, anionCount: c.anionCount, status: c.status })).sort((a, b) => `${a.anionId}|${a.cationId}`.localeCompare(`${b.anionId}|${b.cationId}`));
  assert.deepEqual(projection(unity.cells), projection(matrix.cells), 'Unity/Pages 2D cell drift');
}
console.log(JSON.stringify({ result: 'passed', jsonCount, assetCount, relativeMarkdownLinks: linkCount, directPackages: Object.keys(manifest.dependencies).length, cells: matrix.cells.length, exclusions: matrix.cells.filter(c => c.status === 'excluded').length, unityParity: parityIndex >= 0 }, null, 2));
