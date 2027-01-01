import { ascii, atomCounts, buildProjection } from './compound-matrix-model.js';

const $ = id => document.getElementById(id);
const compact = matchMedia('(max-width: 1000px)');
const phone = matchMedia('(max-width: 760px)');
const options = $('options');
const nativePopover = 'popover' in HTMLElement.prototype;
const families = {
  BinarySalt: { vi: 'Muối nhị nguyên', en: 'Binary salt', color: '#088272', shape: 'round' },
  OxySalt: { vi: 'Muối chứa oxi', en: 'Oxy salt', color: '#306dc8', shape: 'diamond' },
  Hydroxide: { vi: 'Hiđroxit', en: 'Hydroxide', color: '#8050bd', shape: 'square' },
  Acid: { vi: 'Axit', en: 'Acid', color: '#cf472f', shape: 'triangle' },
  AmmoniumSalt: { vi: 'Muối amoni', en: 'Ammonium salt', color: '#b74180', shape: 'ring' },
  MetalOxide: { vi: 'Oxit kim loại', en: 'Metal oxide', color: '#c05721', shape: 'square' },
  NonmetalOxide: { vi: 'Oxit phi kim', en: 'Nonmetal oxide', color: '#088272', shape: 'triangle' },
  Molecular: { vi: 'Phân tử', en: 'Molecular', color: '#087b94', shape: 'dash' }
};
const phases = {
  Solid: { vi: 'Rắn', en: 'Solid', color: '#7854bb', shape: 'square' },
  Liquid: { vi: 'Lỏng', en: 'Liquid', color: '#2175c9', shape: 'round' },
  Gas: { vi: 'Khí', en: 'Gas', color: '#c05721', shape: 'ring' }
};
const water = {
  Soluble: { vi: 'Tan', en: 'Soluble', color: '#2175c9', shape: 'round' },
  SlightlySoluble: { vi: 'Ít tan', en: 'Slightly soluble', color: '#088272', shape: 'triangle' },
  Insoluble: { vi: 'Không tan', en: 'Insoluble', color: '#c05721', shape: 'square' },
  ReactsWithWater: { vi: 'Phản ứng với nước', en: 'Reacts with water', color: '#9056ca', shape: 'diamond' },
  Solvent: { vi: 'Dung môi', en: 'Solvent', color: '#087b94', shape: 'dash' },
  Unknown: { vi: 'Chưa rõ', en: 'Unknown', color: '#737f91', shape: 'ring' }
};
const groupings = { waterGroup: water, phaseGroup: phases, family: families };
const terms = {
  Solid: 'Rắn', Liquid: 'Lỏng', Aqueous: 'Dung dịch', Gas: 'Khí',
  corrosive: 'ăn mòn', toxic: 'độc', oxidizer: 'oxi hóa',
  'gas-release-potential': 'có thể sinh khí', 'heavy-metal': 'kim loại nặng',
  'water-reactive': 'phản ứng với nước', 'environmental-hazard': 'nguy hại môi trường',
  carcinogenic: 'nguy cơ gây ung thư'
};
const scopeVi = {
  'sodium|chloride': 'Ví dụ NaCl rắn minh họa tỉ lệ ion 1 : 1. Nguồn chỉ xác nhận thành phần.',
  'barium|sulfate': 'Trong ví dụ dung dịch được trích dẫn, BaSO₄ là kết tủa. Nguồn không cho ngưỡng nồng độ.',
  'hydrogen|hydroxide': 'Nước là sản phẩm trong ví dụ trung hòa axit mạnh với hiđroxit trong nước. H⁺ là ký hiệu rút gọn.',
  'hydrogen|acetate': 'Ví dụ mô tả cân bằng giữa CH₃COOH, ion axetat và hiđroni trong nước. Công thức bảo toàn số nguyên tử.',
  'ammonium|oxide': 'Mô hình loại oxit amoni tự do khỏi danh mục chất bền.',
  'ammonium|hydroxide': 'Mô hình dùng cân bằng amoniac trong nước cho tổ hợp này.',
  'hydrogen|bicarbonate': 'Cân bằng axit cacbonic đã được biểu diễn ở cặp H⁺ và CO₃²⁻.',
  'silver|hydroxide': 'Danh mục biểu diễn sự chuyển thành oxit bạc và nước.',
  'mercury-two|hydroxide': 'Danh mục dùng oxit thủy ngân(II) ngậm nước cho tổ hợp này.',
  'oxide:H:1': 'Nước đã có trong danh mục cặp ion H⁺ và O²⁻.'
};
for (const id of ['aluminium', 'iron-three', 'chromium-three']) {
  scopeVi[id + '|bicarbonate'] = 'Danh mục loại hiđrocacbonat đơn giản này do thủy phân mạnh.';
}

let lang = 'vi', dark = false;
try {
  if (localStorage.getItem('chem3d_lang') === 'en') lang = 'en';
  dark = ['dark', 'universe'].includes(localStorage.getItem('chem3d_theme'));
} catch {}
const text = (vi, en) => lang === 'vi' ? vi : en;
const term = word => lang === 'vi' && terms[word] ? terms[word] : word.replace(/([a-z])([A-Z])/g, '$1 $2').replaceAll('-', ' ');
const normalize = value => ascii(value).normalize('NFKD').replace(/\p{Diacritic}/gu, '').replaceAll('−', '-').toLowerCase();
const translated = [...document.querySelectorAll('[data-en]')].map(el => [el, el.textContent]);
let model, view, evidence, selected = null, layer = null;
const byCoordinate = new Map();
const byFormula = new Map();
const layerButtons = new Map();
const legendButtons = new Map();
let grouping = $('groupBy').value, activeGroup = null;
const markerFor = p => p.formula && groupings[grouping][p[grouping]];
const registryId = () => $('registry').value === 'ions' ? 'ions' : $('oxideModel').value;

function node(tag, content) {
  const element = document.createElement(tag);
  element.textContent = content;
  return element;
}

function symbol(marker) {
  const icon = document.createElement('i');
  icon.className = 'symbol ' + marker.shape;
  icon.style.setProperty('--marker', marker.color);
  icon.setAttribute('aria-hidden', 'true');
  return icon;
}

function setLanguage() {
  document.documentElement.lang = lang;
  for (const [el, vi] of translated) el.textContent = text(vi, el.dataset.en);
  document.title = document.querySelector('h1').textContent + ' · Chemistry Lab';
  $('langToggle').textContent = text('English', 'Tiếng Việt');
  $('langToggle').lang = text('en', 'vi');
  $('openSearch').setAttribute('aria-label', text('Tìm công thức hoặc ion', 'Find a formula or ion'));
  $('searchInput').placeholder = text('Công thức, ion, tên chất…', 'Formula, ion, compound…');
  $('panelScrim').setAttribute('aria-label', text('Đóng', 'Close'));
  const titles = {
    zoomIn: ['Phóng to', 'Zoom in'], zoomOut: ['Thu nhỏ', 'Zoom out'],
    resetCamera: ['Đặt lại góc nhìn', 'Reset view'], toggleFullscreen: ['Mở rộng', 'Expand view']
  };
  for (const [id, values] of Object.entries(titles)) {
    $(id).title = text(...values);
    $(id).setAttribute('aria-label', $(id).title);
  }
  if (!view) return;
  for (const input of document.querySelectorAll('input[name=family]')) {
    input.parentElement.querySelector('span').textContent = families[input.value][lang];
  }
  populateAxes();
  filter();
  renderDetail();
}

function setTheme() {
  document.documentElement.dataset.theme = dark ? 'dark' : 'default';
  $('themeToggle').checked = dark;
  view?.themeChanged();
}

function buildFilters() {
  for (const [id, family] of Object.entries(families)) {
    const input = document.createElement('input');
    input.type = 'checkbox';
    input.name = 'family';
    input.value = id;
    input.checked = true;
    const label = document.createElement('label');
    label.append(input, node('span', family[lang]), node('small', ''));
    $('familyFilters').append(label);
  }
}

function buildLegend() {
  const grid = model.grids[registryId()];
  const title = $('groupBy').selectedOptions[0].textContent;
  const legend = $('legendGroups');
  legend.setAttribute('aria-label', title);
  $('groupBy').title = grouping === 'family' ? title : title + text(' (mô phỏng)', ' (simulation)');
  legendButtons.clear();
  legend.replaceChildren();
  for (const [id, marker] of Object.entries(groupings[grouping])) {
    const total = grid.records.filter(p => p.formula && p[grouping] === id).length;
    if (!total) continue;
    const button = document.createElement('button');
    const count = node('small', '');
    // Keep the legend stable as proximity filtering changes counts.
    count.style.minInlineSize = String(total).length + 'ch';
    button.append(symbol(marker), node('span', marker[lang]), count);
    button.title = (id === 'Liquid' ? text('Gồm cả dung dịch. ', 'Includes aqueous solutions. ') : '')
      + text('Chọn để lọc, chọn lại để bỏ lọc', 'Select to filter, select again to clear');
    button.onclick = () => {
      activeGroup = activeGroup === id ? null : id;
      filter();
    };
    legendButtons.set(id, button);
    legend.append(button);
  }
}

function populateAxes(reset = false) {
  const id = registryId();
  const grid = model.grids[id];
  const oxide = id === 'oxides';
  $('oxideRoute').hidden = id === 'ions';
  $('oxygenField').hidden = oxide;
  $('xName').textContent = oxide ? text('Nguyên tố', 'Element') : text('Nguyên tố / nhóm', 'Element / group');
  $('yName').textContent = oxide ? text('Số nguyên tử O', 'O atoms') : 'Anion';
  $('zName').textContent = oxide ? text('Số oxi hóa', 'Oxidation state') : text('Điện tích cation', 'Cation charge');
  $('axisX').textContent = $('xName').textContent;
  $('axisY').textContent = id === 'oxidePairs' ? 'O²⁻' : $('yName').textContent;
  $('yFilter').closest('label').hidden = id === 'oxidePairs';
  $('axisZ').textContent = $('zName').textContent;
  for (const input of document.querySelectorAll('input[name=family]')) {
    input.parentElement.hidden = !grid.records.some(p => p.family === input.value && p.formula);
  }
  buildLegend();
  $('graphDescription').textContent = [$('registry').selectedOptions[0].textContent,
    ...['X', 'Y', 'Z'].map(axis => axis + ' ' + $('axis' + axis).textContent)].join(', ');
  const fill = (select, values, indexed = true) => {
    const previous = select.value;
    select.replaceChildren(new Option(text('Tất cả', 'All'), ''));
    values.forEach((label, i) => select.add(new Option(label, indexed ? i : label)));
    if (!reset) select.value = previous;
  };
  fill($('xFilter'), grid.x);
  fill($('yFilter'), grid.y);
  fill($('oxygenFilter'), [...new Set(grid.records.map(p => p.oxygenCount))].sort((a, b) => a - b), false);
  if (!reset && layerButtons.size) return;
  layer = null;
  layerButtons.clear();
  $('layers').replaceChildren();
  grid.z.forEach((label, i) => {
    const z = i + 1;
    const button = node('button', label);
    button.onclick = () => {
      layer = layer === z ? null : z;
      filter();
    };
    layerButtons.set(z, button);
    $('layers').append(button);
  });
}

function filter() {
  const chosen = name => new Set([...document.querySelectorAll('input[name=' + name + ']:checked')].map(i => i.value));
  const enabled = chosen('family');
  const confidence = chosen('confidence');
  const grid = model.grids[registryId()];
  const oxygen = $('oxygenFilter').value;
  const x = $('xFilter').value, y = $('yFilter').value;
  const nearby = $('zoomRevealMode').checked;
  const showExcluded = $('showRejected').checked;
  const evidenceOnly = $('evidenceOnly').checked, flagged = $('hazardOnly').checked;
  const counts = new Map();
  const totals = new Map();
  const increment = key => totals.set(key, (totals.get(key) || 0) + 1);
  const shown = [];
  let accepted = 0;
  for (const p of grid.records) {
    p.visible = false;
    if (oxygen && p.oxygenCount !== Number(oxygen)) continue;
    if ((x && p.x !== Number(x)) || (y && p.y !== Number(y))) continue;
    if (p.formula) {
      increment(p.family);
      increment(p.confidence);
    } else increment('excluded');
    if (!enabled.has(p.family)) continue;
    if (p.exceptionReason ? !showExcluded : !confidence.has(p.confidence)) continue;
    if (evidenceOnly && p.status !== 'literatureSupported') continue;
    if (flagged && !p.hazards?.length) continue;
    if (nearby && !view.nearby(p)) continue;
    // Each control counts matches before applying its own selection.
    const inLayer = layer === null || layer === p.z;
    // Family checkbox totals and legend totals have different scopes.
    if (inLayer && p.formula) increment('legend:' + p[grouping]);
    if (activeGroup && (!p.formula || p[grouping] !== activeGroup)) continue;
    counts.set(p.z, (counts.get(p.z) || 0) + 1);
    if (!inLayer) continue;
    p.visible = true;
    shown.push(p);
    if (p.formula) accepted++;
  }
  const countLabel = (element, key) => {
    const count = String(totals.get(key) || 0);
    if (element.textContent !== count) element.textContent = count;
  };
  for (const input of document.querySelectorAll('input[name=family]')) countLabel(input.parentElement.lastElementChild, input.value);
  for (const [id, button] of legendButtons) {
    countLabel(button.lastElementChild, 'legend:' + id);
    button.setAttribute('aria-pressed', activeGroup === id);
    button.disabled = !totals.has('legend:' + id) && activeGroup !== id;
  }
  countLabel($('reviewedCount'), 'Reviewed');
  countLabel($('derivedCount'), 'RuleDerived');
  countLabel($('rejectedCount'), 'excluded');
  const max = Math.max(1, ...counts.values());
  for (const [z, button] of layerButtons) {
    const count = counts.get(z) || 0;
    button.disabled = !count && z !== layer;
    button.setAttribute('aria-pressed', z === layer);
    button.style.setProperty('--height', Math.max(3, 35 * count / max) + 'px');
    button.title = $('zName').textContent + ' +' + z + ' · ' + count + text(' điểm', ' points');
    button.setAttribute('aria-label', button.title);
  }
  $('allLayers').setAttribute('aria-pressed', layer === null);
  const active = [activeGroup, oxygen, x, y, layer !== null, nearby, showExcluded, evidenceOnly, flagged,
    enabled.size < Object.keys(families).length, confidence.size < 2].filter(Boolean).length;
  $('filterCount').hidden = !active;
  $('filterCount').textContent = active;
  $('empty').hidden = shown.length > 0;
  const excluded = shown.length - accepted;
  $('visibleCount').textContent = accepted;
  $('pointUnit').textContent = text(' điểm', accepted === 1 ? ' point' : ' points');
  const mode = $('viewMode').value;
  const inner = mode === 'xy' ? 'zName' : mode === 'xz' ? 'yName' : 'xName';
  let summary = text('Trong mỗi ô · ', 'Within cells · ') + $(inner).textContent;
  if (mode === 'perspective') {
    summary = $('zName').textContent + (layer === null ? ' ' + grid.z[0] + ' … ' + grid.z.at(-1) : ' +' + layer);
  } else if (mode === 'xy') {
    summary = $('zName').textContent + text(' tăng từ trái sang phải trong ô', ' increases left to right in each cell');
  }
  $('layerSummary').textContent = summary;
  $('excludedTotal').textContent = excluded ? ' · ' + excluded + text(' bị loại', ' excluded') : '';
  view.setPoints(shown, layer, nearby);
  if (selected && (selected.registry !== registryId() || !selected.visible)) select(null);
  if (shown.length === 1 && shown[0] !== selected && !nearby) select(shown[0]);
}

function resetFilters() {
  activeGroup = null;
  for (const input of document.querySelectorAll('#filterPanel input')) input.checked = Boolean(input.name);
  $('filterPanel').scrollTop = 0;
  populateAxes(true);
  view.setRegistry(registryId());
  filter();
}

function describe(p) {
  if (p.isOxideRoute) return p.xLabel + text(' ở số oxi hóa ', ' at oxidation state ') + p.yLabel;
  return p.xLabel + ' / ' + p.yLabel;
}

function renderScope(p) {
  const scope = $('scope');
  const supported = p.status === 'literatureSupported';
  let title = text('Thành phần hình thức', 'Formal composition');
  let explanation = text('Tỉ lệ trung hòa điện. Độ bền và khả năng phản ứng cần bằng chứng riêng.',
    'The ratio balances charge. Stability and reactivity need separate evidence.');
  if (p.exceptionReason) {
    title = text('Lý do loại', 'Exclusion reason');
    explanation = text(scopeVi[p.coordinate] || p.exceptionReason, p.exceptionReason);
  } else if (p.isOxideRoute) {
    title = text('Công thức thực nghiệm', 'Empirical formula');
    explanation = text('Tỉ lệ nguyên tử theo số oxi hóa trong danh mục oxit. Số oxi hóa ở đây không biểu thị ion tự do.',
      'Atom ratio from the oxide catalogue. The oxidation state does not imply a free ion.');
  } else if (supported) {
    title = text('Phạm vi bằng chứng', 'Evidence scope');
    explanation = text(scopeVi[p.coordinate] || p.notes, p.notes);
  }
  scope.replaceChildren(node('h4', title), node('p', explanation));
  if (supported) {
    for (const id of p.evidenceIds) {
      const item = evidence.get(id);
      if (!item?.url.startsWith('https://')) continue;
      const link = node('a', item.title);
      link.href = item.url;
      link.target = '_blank';
      link.rel = 'noopener noreferrer';
      scope.append(link);
    }
  }
}

function groupLabel(point, field = grouping) {
  const key = point[field];
  const label = groupings[field][key][lang];
  if (field === 'family' || key === 'Unknown' || key === 'Solvent') return label;
  if (field === 'phaseGroup' && point.phase === 'Aqueous') return text('Lỏng (dung dịch)', 'Liquid (aqueous)');

  return point.confidence === 'Reviewed' ? label : label + text(' (ước tính)', ' (estimate)');
}

function renderDetail() {
  const p = selected;
  if (!p) return;
  const title = p.formula || text('Bị loại', 'Excluded');
  $('detailCategory').textContent = p.formula && grouping === 'family'
    ? groupLabel(p, 'waterGroup') : families[p.family][lang];
  $('detailMarker').hidden = !p.formula;
  $('detailFormula').textContent = title;
  const grid = model.grids[p.registry];
  $('detailName').textContent = 'X ' + grid.x[p.x] + ' · Y ' + grid.y[p.y] + ' · Z +' + p.z;
  $('detailCoordinate').textContent = p.coordinate;
  $('balanceTitle').textContent = p.isOxideRoute ? text('Cân bằng số oxi hóa', 'Oxidation balance') : text('Cân bằng điện tích', 'Charge balance');
  $('ratioLabel').textContent = p.isOxideRoute ? p.xLabel + ' : O' : 'Cation : anion';
  $('detailRatio').textContent = p.cationCount + ' : ' + p.anionCount;
  $('detailOxygen').textContent = p.oxygenCount;
  const left = p.xLabel;
  const right = p.isOxideRoute ? 'O' : p.yLabel;
  $('detailIons').replaceChildren(node('span', p.cationCount + ' ' + left), p.isOxideRoute ? '∶' : '+', node('span', p.anionCount + ' ' + right));
  $('chargeSum').textContent = p.cationCount + ' × (+' + p.positive + ') + ' + p.anionCount + ' × (−' + Math.abs(p.negative) + ') = 0';
  renderScope(p);
  $('atomsRow').hidden = $('massRow').hidden = $('simulation').hidden = $('related').hidden = !p.formula;
  if (!p.formula) return;
  $('detailAtoms').textContent = Object.entries(atomCounts(p.formula)).map(([symbol, count]) => count + ' ' + symbol).join(' · ');
  $('detailMass').textContent = p.molarMass.toFixed(3) + ' g/mol';
  $('detailMarker').replaceChildren(symbol(markerFor(p)), groupLabel(p));
  const showWater = grouping === 'phaseGroup';
  $('detailPropertyName').textContent = showWater ? text('Độ tan', 'Water solubility') : text('Trạng thái', 'Phase');
  $('detailProperty').textContent = showWater ? groupLabel(p, 'waterGroup') : term(p.phase);
  $('detailConfidence').textContent = p.confidence === 'Reviewed' ? text('Danh mục cũ', 'Legacy record') : text('Ước tính theo luật', 'Rule estimate');
  const swatch = document.createElement('i');
  swatch.style.backgroundColor = p.colour;
  $('detailColour').replaceChildren(swatch, p.colour);
  $('detailHazards').hidden = !p.hazards.length;
  $('detailHazards').textContent = text('Cờ mô phỏng từ thành phần và danh mục · ', 'Flags from components and catalogue · ') + p.hazards.map(term).join(', ');
  $('detailNotes').textContent = [p.propertyRecord?.appearance, p.propertyRecord?.notes].filter(Boolean).join(' ');
  $('legacy').hidden = !$('detailNotes').textContent;
  const others = byFormula.get(p.formula).filter(point => point !== p);
  $('related').hidden = !others.length;
  $('related').replaceChildren(node('h4', text('Cùng công thức', 'Same formula')));
  for (const other of others) {
    const button = node('button', describe(other));
    button.onclick = () => reveal(other);
    $('related').append(button);
  }
}

function select(point, inspect = false) {
  if (point !== selected) {
    $('legacy').open = false;
    $('inspectorPanel').scrollTop = 0;
  }
  selected = point;
  view.select(point);
  renderDetail();
  if (point && inspect) {
    if (document.body.classList.contains('fullscreen')) toggleFullscreen();
    setPanel($('inspectorPanel'));
  } else if (!point && !$('inspectorPanel').hidden) {
    setPanel(null);
  }
}

function reveal(point) {
  if (point.registry !== registryId() || !point.visible) {
    $('registry').value = point.registry === 'ions' ? 'ions' : 'oxides';
    $('oxideModel').value = point.registry === 'oxidePairs' ? 'oxidePairs' : 'oxides';
    resetFilters();
    $('showRejected').checked = !!point.exceptionReason;
    filter();
  }
  select(point, true);
  view.focus(point);
}

function hover(point, event) {
  const tip = $('hoverCard');
  tip.hidden = !point;
  if (!point) return;
  let label = (point.formula || text('Bị loại', 'Excluded')) + ' · ' + describe(point);
  if (point.formula) label += '\n' + groupLabel(point) + ' · ' +
    groupLabel(point, grouping === 'family' ? 'waterGroup' : 'family');
  if (tip.textContent !== label) tip.textContent = label;
  tip.style.left = Math.max(0, Math.min(event.offsetX + 15, $('viewport').clientWidth - tip.offsetWidth)) + 'px';
  tip.style.top = Math.max(0, event.offsetY - tip.offsetHeight - 12) + 'px';
}

let searchIndex = 0;
function search() {
  const query = normalize($('searchInput').value.trim());
  const words = query.split(/\s+/);
  const matches = model.points.filter(p => query ? words.every(word => p.search.includes(word)) : p.confidence === 'Reviewed');
  if (query) {
    const rank = p => p.key === query ? 0 : p.key.startsWith(query) ? 1 : 2;
    matches.sort((a, b) => rank(a) - rank(b));
  }
  const results = $('searchResults');
  const fragment = document.createDocumentFragment();
  searchIndex = 0;
  const seen = new Set();
  for (const p of matches) {
    if (p.formula && seen.has(p.formula)) continue;
    if (p.formula) seen.add(p.formula);
    const button = document.createElement('button');
    const marker = markerFor(p);
    if (marker) button.append(symbol(marker));
    button.append(node('strong', p.formula || text('Bị loại', 'Excluded')),
      node('small', marker ? groupLabel(p) + ' · ' + describe(p) : describe(p)));
    button.onclick = () => {
      $('searchDialog').close();
      reveal(p);
    };
    fragment.append(button);
  }
  results.replaceChildren(fragment);
  if (!matches.length) results.append(node('p', text('Không tìm thấy tọa độ phù hợp.', 'No matching coordinates.')));
  else results.firstChild.classList.add('active');
  results.scrollTop = 0;
}

function openSearch() {
  closeOptions();
  $('searchInput').value = '';
  search();
  $('searchDialog').showModal();
  $('searchInput').focus();
}

function setPanel(panel) {
  const filters = $('filterPanel');
  const inspector = $('inspectorPanel');
  const trigger = filters.hidden ? $('viewport') : $('toggleFiltersDesktop');
  filters.hidden = panel !== filters;
  inspector.hidden = panel !== inspector;
  $('toggleFiltersDesktop').setAttribute('aria-expanded', !filters.hidden);
  $('stage').inert = compact.matches && !!panel;
  if (panel) panel.querySelector('[data-close]').focus();
  else trigger.focus();
}

function closeOptions() {
  if (nativePopover) options.hidePopover();
  else {
    options.hidden = true;
    $('more').setAttribute('aria-expanded', 'false');
  }
}

function toggleFullscreen() {
  closeOptions();
  setPanel(null);
  const expanded = document.body.classList.toggle('fullscreen');
  $(expanded ? 'exitFullscreen' : phone.matches ? 'more' : 'toggleFullscreen').focus();
}

function layoutTools() {
  if (phone.matches) options.prepend($('cameraTools'));
  else $('more').before($('cameraTools'));
}

function bind() {
  layoutTools();
  phone.addEventListener('change', layoutTools);
  compact.addEventListener('change', () => {
    $('stage').inert = compact.matches && !!document.querySelector('aside:not([hidden])');
  });
  if (nativePopover) options.hidden = false;
  else {
    $('more').setAttribute('aria-expanded', 'false');
    $('more').onclick = () => {
      options.hidden = !options.hidden;
      $('more').setAttribute('aria-expanded', !options.hidden);
    };
    document.addEventListener('click', event => {
      if (!event.target.closest('#more, #options')) closeOptions();
    });
  }
  $('langToggle').onclick = () => {
    lang = text('en', 'vi');
    try { localStorage.setItem('chem3d_lang', lang); } catch {}
    setLanguage();
  };
  $('themeToggle').onchange = () => {
    dark = $('themeToggle').checked;
    setTheme();
    try { localStorage.setItem('chem3d_theme', document.documentElement.dataset.theme); } catch {}
  };
  $('groupBy').onchange = event => {
    grouping = event.target.value;
    activeGroup = null;
    view.setGrouping(grouping, groupings[grouping]);
    buildLegend();
    filter();
    renderDetail();
  };
  $('registry').onchange = () => {
    $('oxideModel').value = 'oxides';
    resetFilters();
  };
  $('filterPanel').onchange = ({ target }) => {
    if (target === $('oxideModel')) resetFilters();
    else filter();
  };
  $('allLayers').onclick = () => { layer = null; filter(); };
  $('resetFilters').onclick = $('selectAllFamilies').onclick = resetFilters;
  $('toggleFormulaLabels').onchange = event => view.showLabels(event.target.checked);
  $('showGrid').onchange = event => view.showGrid(event.target.checked);
  $('viewMode').onchange = () => {
    view.setView($('viewMode').value);
    filter();
  };
  $('resetCamera').onclick = () => {
    $('viewMode').value = 'perspective';
    $('viewMode').onchange();
  };
  $('zoomIn').onclick = () => view.zoom(1.3);
  $('zoomOut').onclick = () => view.zoom(1 / 1.3);
  $('toggleFullscreen').onclick = $('exitFullscreen').onclick = toggleFullscreen;
  $('toggleFiltersDesktop').onclick = () => setPanel($('filterPanel').hidden ? $('filterPanel') : null);
  for (const button of document.querySelectorAll('[data-close], #panelScrim')) button.onclick = () => setPanel(null);
  $('openSearch').onclick = openSearch;
  $('closeSearch').onclick = () => $('searchDialog').close();
  $('searchDialog').onclick = event => {
    if (event.target === $('searchDialog')) $('searchDialog').close();
  };
  $('searchInput').oninput = search;
  $('searchInput').onkeydown = event => {
    const buttons = $('searchResults').querySelectorAll('button');
    if (!buttons.length) return;
    if (event.key === 'Enter') {
      event.preventDefault();
      buttons[searchIndex].click();
    }
    if (event.key !== 'ArrowDown' && event.key !== 'ArrowUp') return;
    event.preventDefault();
    buttons[searchIndex].classList.remove('active');
    searchIndex = (searchIndex + (event.key === 'ArrowDown' ? 1 : -1) + buttons.length) % buttons.length;
    buttons[searchIndex].classList.add('active');
    buttons[searchIndex].scrollIntoView({ block: 'nearest' });
  };
  document.addEventListener('keydown', event => {
    if ((event.ctrlKey || event.metaKey) && event.key.toLowerCase() === 'k') {
      event.preventDefault();
      openSearch();
    } else if (event.key === 'Escape' && !$('searchDialog').open) {
      if (nativePopover && options.matches(':popover-open')) return;
      if (!nativePopover && !options.hidden) {
        closeOptions();
        $('more').focus();
      } else if (document.querySelector('aside:not([hidden])')) setPanel(null);
      else if (document.body.classList.contains('fullscreen')) toggleFullscreen();
      else select(null);
    }
  });
}

async function init() {
  setLanguage();
  setTheme();
  $('loadingMessage').textContent = text('Đang dựng ma trận…', 'Loading matrix…');
  const [response, { createView }] = await Promise.all([
    fetch('../../Assets/ChemistryLab/Resources/Chemistry/compound-generation-matrix.json'),
    import('./compound-matrix-view.js')
  ]);
  if (!response.ok) throw new Error('Matrix HTTP ' + response.status);
  const source = await response.json();
  model = buildProjection(source);
  evidence = new Map(source.matrix2D.evidence.map(item => [item.id, item]));
  for (const p of model.points) {
    byCoordinate.set(p.coordinate, p);
    if (p.formula) {
      if (!byFormula.has(p.formula)) byFormula.set(p.formula, []);
      byFormula.get(p.formula).push(p);
    }
    p.key = normalize(p.formula || '');
    const family = families[p.family];
    p.search = normalize([p.formula, p.name, p.coordinate, p.xLabel, p.yLabel, p.family, family.vi, family.en,
      p.phase, terms[p.phase], phases[p.phaseGroup]?.vi, p.phaseGroup,
      water[p.waterGroup]?.vi, water[p.waterGroup]?.en, ...(p.hazards || [])].join(' '));
  }
  const accepted = model.points.filter(p => p.formula);
  if (accepted.length !== 565 || byFormula.size !== 541 || byCoordinate.size !== model.points.length) {
    throw new Error('Unexpected matrix coverage');
  }
  // Reserve the clearest label positions for the cited examples and catalogue records.
  const priority = point => point.status === 'literatureSupported' ? 0 : point.propertyRecord ? 1 : 2;
  model.points.sort((a, b) => priority(a) - priority(b) || Number(a.registry === 'oxidePairs') - Number(b.registry === 'oxidePairs'));
  for (const grid of Object.values(model.grids)) grid.records.sort((a, b) => priority(a) - priority(b));
  buildFilters();
  view = createView(model, point => select(point, true), hover, filter);
  view.setGrouping(grouping, groupings[grouping]);
  bind();
  setLanguage();
  $('loadingScreen').hidden = true;
  document.body.dataset.loadState = 'success';
  const sample = accepted[0];
  window.__CHEM_MATRIX_DEBUG__ = {
    ready: true, accepted: accepted.length, uniqueFormulas: byFormula.size,
    layout: view.snapshot,
    reviewed: accepted.filter(p => p.confidence === 'Reviewed').length,
    rejected: source.exclusions.length, renderer: view.renderer.info,
    sampleRecord: { formula: sample.formula, colour: sample.colour },
    get sampleMaterialColour() { return markerFor(sample).color; },
    get sampleInstanceColour() { return markerFor(sample).color; },
    cameraPosition: view.cameraPosition,
    select(coordinate) {
      const point = byCoordinate.get(coordinate);
      if (point) reveal(point);
      return !!point;
    }
  };
}

init().catch(error => {
  console.error(error);
  document.body.dataset.loadState = 'error';
  $('loadingMessage').textContent = text('Không tải được dữ liệu hoặc đồ thị WebGL.', 'Matrix data or WebGL unavailable.');
  window.__CHEM_MATRIX_DEBUG__ = { ready: false, error: error.message };
});
