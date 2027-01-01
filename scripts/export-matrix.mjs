import { readFileSync, writeFileSync } from 'node:fs';
import { createHash } from 'node:crypto';
import { fileURLToPath } from 'node:url';
import { resolve } from 'node:path';
import { buildIonMatrix } from '../docs/chemistry/compound-matrix-model.js';
export { ascii, gcd } from '../docs/chemistry/compound-matrix-model.js';

export const root = fileURLToPath(new URL('../', import.meta.url));
export const sourcePath = 'Assets/ChemistryLab/Resources/Chemistry/compound-generation-matrix.json';
export const outputPath = 'docs/chemistry/compound-matrix-2d.json';

export function exportMatrix(raw) {
  const source = JSON.parse(raw);
  const model = source.matrix2D;
  const { cations, anions, cells } = buildIonMatrix(source);
  return {
    schemaVersion: '2.0', rowAxis: model.rowAxis, columnAxis: model.columnAxis,
    source: sourcePath, sourceSha256: createHash('sha256').update(raw).digest('hex'),
    scope: 'Formal ionic composition with explicitly scoped evidence. Selecting a cell never authorizes synthesis.',
    cations, anions, conditions: model.conditions, evidence: model.evidence, cells,
    separateOxideRecords: source.overrides.filter(item => item.coordinate.startsWith('oxide:')),
    separateOxideExclusions: source.exclusions.filter(item => item.coordinate.startsWith('oxide:'))
  };
}

if (process.argv[1] && resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const result = `${JSON.stringify(exportMatrix(readFileSync(resolve(root, sourcePath), 'utf8')), null, 2)}\n`;
  const destination = resolve(root, outputPath);
  if (process.argv.includes('--check')) {
    if (readFileSync(destination, 'utf8') !== result) throw new Error('Matrix export stale. Run node scripts/export-matrix.mjs');
    console.log('Matrix export matches canonical source and source hash.');
  } else { writeFileSync(destination, result); console.log(`Wrote ${outputPath}`); }
}
