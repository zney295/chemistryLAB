import * as THREE from 'three';
import { OrbitControls } from 'three/addons/controls/OrbitControls.js';

const up = new THREE.Vector3(0, 1, 0);

function markerGeometry(shape) {
  switch (shape) {
    case 'square': return new THREE.PlaneGeometry(Math.SQRT2, Math.SQRT2);
    case 'dash': return new THREE.PlaneGeometry(1.9, .6);
    case 'diamond': return new THREE.CircleGeometry(1, 4);
    case 'triangle': return new THREE.CircleGeometry(1, 3, Math.PI / 2);
    case 'ring': return new THREE.RingGeometry(.54, 1, 24);
    default: return new THREE.CircleGeometry(1, 24);
  }
}

// Project a fixed world-space centre and radius. Only the glyph faces the
// camera, so a square stays square and a hollow marker never turns edge-on.
function markerMaterial(color) {
  return new THREE.ShaderMaterial({
    uniforms: { tint: { value: new THREE.Color(color) } },
    vertexShader: `
      void main() {
        vec4 center = modelViewMatrix * instanceMatrix[3];
        center.xy += position.xy * instanceMatrix[0].x;
        gl_Position = projectionMatrix * center;
      }`,
    fragmentShader: `
      uniform vec3 tint;
      void main() {
        gl_FragColor = vec4(tint, 1.0);
        #include <colorspace_fragment>
      }`
  });
}

export function createView(model, onPick, onHover, onProximityChange) {
  const { points, grids } = model;
  const viewport = document.querySelector('#viewport');
  const canvas = document.querySelector('#scene');
  const overlay = document.querySelector('#overlay');
  const pen = overlay.getContext('2d');
  const scene = new THREE.Scene();
  const renderer = new THREE.WebGLRenderer({ canvas, antialias: true, alpha: true });
  const perspective = new THREE.PerspectiveCamera(36, 1, 0.1, 600);
  const ortho = new THREE.OrthographicCamera(-1, 1, 1, -1, 0.1, 600);
  let camera = perspective;
  const controls = new OrbitControls(camera, canvas);
  controls.maxPolarAngle = Math.PI / 2;
  controls.minDistance = 4;
  controls.maxDistance = 240;
  controls.minZoom = .4;
  controls.maxZoom = 16;
  // Allocate a batch on first use and reuse it on subsequent switches.
  // Changing the legend reassigns meshes without rebuilding the grid or camera.
  const meshes = new Map();
  function setGrouping(field, markers) {
    for (const [id, marker] of Object.entries(markers)) {
      if (meshes.has(marker)) continue;
      const count = points.filter(p => p.formula && p[field] === id).length;
      const mesh = new THREE.InstancedMesh(markerGeometry(marker.shape), markerMaterial(marker.color), count);
      mesh.instanceMatrix.setUsage(THREE.DynamicDrawUsage);
      mesh.frustumCulled = false;
      meshes.set(marker, mesh);
      scene.add(mesh);
    }
    for (const p of points) {
      if (p.formula) p.mesh = meshes.get(markers[p[field]]);
    }
    instancesDirty = true;
    requestDraw();
  }

  for (const p of points) {
    p.position = new THREE.Vector3();
    p.screen = new THREE.Vector3();
  }

  const gridMaterial = new THREE.LineBasicMaterial({ transparent: true, opacity: .42, depthWrite: false });
  const grid = new THREE.LineSegments(new THREE.BufferGeometry(), gridMaterial);
  const plateMaterial = new THREE.MeshBasicMaterial({ transparent: true, opacity: .08,
    side: THREE.DoubleSide, depthWrite: false });
  const plate = new THREE.Mesh(new THREE.PlaneGeometry(1, 1), plateMaterial);
  plate.rotation.x = -Math.PI / 2;
  plate.visible = false;
  scene.add(grid, plate);

  let mode = 'perspective', registry = 'ions';
  let halfX, halfY, halfZ, rise;
  let selected = null, visible = [];
  let labels = true, proximity = false, fitView = true;
  let frame = 0, width = 0, sizeY = 0;
  const activeTicks = [], picking = [];
  const colors = {};
  const scratch = new THREE.Vector3();
  const matrix = new THREE.Matrix4();
  // Look from the low-charge end so successive ion layers separate in projection.
  const direction = new THREE.Vector3(-1.16, .92, 1.24).normalize();
  let instancesDirty = true;

  // A flat view has one cell per pair of visible axes. Give every value of
  // the hidden axis its own slot, including when a filter hides its neighbours.
  function flatGrid(data, line, tick) {
    const [u, v] = mode;
    const depth = ['x', 'y', 'z'].find(axis => !mode.includes(axis));
    const index = (p, axis) => p[axis] - (axis === 'z' ? 1 : 0);
    const cells = new Map();
    for (const p of data.records) {
      const key = index(p, u) + data[u].length * index(p, v);
      if (!cells.has(key)) cells.set(key, []);
      cells.get(key).push(p);
    }
    const max = Math.max(...Array.from(cells.values(), cell => cell.length));
    const cols = Math.min(max, Math.max(2, Math.round(Math.sqrt(1.55 * max * data[v].length / data[u].length))));
    const rows = Math.ceil(max / cols);
    const dx = cols + .75;
    const dy = rows + .75;
    halfX = data[u].length * dx / 2;
    halfY = data[v].length * dy / 2;
    const cx = i => (i + .5) * dx - halfX;
    const cy = i => (i + .5) * dy - halfY;
    for (const cell of cells.values()) {
      cell.sort((a, b) => a[depth] - b[depth]);
      cell.forEach((p, i) => {
        const count = Math.min(cols, cell.length - Math.floor(i / cols) * cols);
        const offsetX = i % cols - (count - 1) / 2;
        const offsetY = (Math.ceil(cell.length / cols) - 1) / 2 - Math.floor(i / cols);
        p.position.set(cx(index(p, u)) + offsetX, cy(index(p, v)) + offsetY, 0);
      });
    }
    for (let i = 0; i <= data[u].length; i++) {
      const x = i * dx - halfX;
      line(x, -halfY, -.5, x, halfY, -.5);
      if (i < data[u].length) tick(cx(i), -halfY, 0, data[u][i], u, 0, 16);
    }
    for (let i = 0; i <= data[v].length; i++) {
      const y = i * dy - halfY;
      line(-halfX, y, -.5, halfX, y, -.5);
      if (i < data[v].length) tick(-halfX, cy(i), 0, data[v][i], v, -30, 0);
    }
  }

  function spatialGrid(data, line, tick) {
    const step = 1.65;
    const pitch = registry === 'ions' ? 1.6 : 3.6;
    rise = registry === 'ions' ? 8.5 : registry === 'oxides' ? 4.5 : 5.8;
    halfX = (data.x.length - 1) * step / 2;
    halfY = Math.max(1, (data.y.length - 1) * pitch / 2);
    halfZ = (data.z.length - 1) * rise / 2;
    const floor = -halfZ - .7;
    const xAt = i => i * step - halfX;
    const yAt = i => data.y.length === 1 ? 0 : halfY - i * pitch;
    data.records.forEach(p => p.position.set(xAt(p.x), (p.z - 1) * rise - halfZ, yAt(p.y)));
    data.x.forEach((label, i) => {
      const x = xAt(i);
      line(x, floor, halfY, x, floor, -halfY);
      if (i % 5 === 0 || i === data.x.length - 1) line(x, floor, -halfY, x, halfZ, -halfY);
      tick(x, floor, halfY, label, 'x', 0, 14);
    });
    data.y.forEach((label, i) => {
      const z = yAt(i);
      line(-halfX, floor, z, halfX, floor, z);
      tick(-halfX, floor, z, label, 'y', -24, 10);
    });
    data.z.forEach((label, i) => {
      const y = i * rise - halfZ;
      line(-halfX, y, -halfY, halfX, y, -halfY);
      line(-halfX, y, halfY, -halfX, y, -halfY);
      tick(-halfX, y, -halfY, label, 'z', -22, 0);
    });
    line(-halfX, floor, halfY, -halfX, halfZ, halfY);
    plate.scale.set(2 * halfX + 1, 2 * halfY + 1, 1);
  }

  function rebuildGrid() {
    const lines = [];
    activeTicks.length = 0;
    const line = (...ends) => lines.push(...ends);
    const tick = (x, y, z, text, axis, dx = 0, dy = 0) =>
      activeTicks.push({ pos: new THREE.Vector3(x, y, z), text, axis, dx, dy });
    if (camera === ortho) flatGrid(grids[registry], line, tick);
    else spatialGrid(grids[registry], line, tick);
    activeTicks.sort((a, b) => Number(b.axis === 'z') - Number(a.axis === 'z'));
    grid.geometry.dispose();
    grid.geometry = new THREE.BufferGeometry();
    grid.geometry.setAttribute('position', new THREE.Float32BufferAttribute(lines, 3));
  }

  let layer = null;
  function updatePlate() {
    plate.visible = layer !== null && camera === perspective;
    if (plate.visible) plate.position.y = (layer - 1) * rise - halfZ - .55;
  }

  function setRegistry(next) {
    if (activeTicks.length && next === registry) {
      fitView = true;
      fit();
      requestDraw();
      return;
    }
    registry = next;
    setView(mode);
  }

  function requestDraw() {
    if (!frame) frame = requestAnimationFrame(draw);
  }

  function themeChanged() {
    const style = getComputedStyle(document.documentElement);
    for (const id of ['grid', 'paper', 'ink', 'accent', 'x', 'y', 'z', 'danger']) {
      colors[id] = style.getPropertyValue('--' + id).trim();
    }
    gridMaterial.color.set(colors.grid);
    plateMaterial.color.set(colors.accent);
    requestDraw();
  }

  function resize() {
    width = viewport.clientWidth;
    sizeY = viewport.clientHeight;
    if (!width || !sizeY) return;
    // Limit backing pixels on high-DPI screens without dropping any coordinates.
    const density = Math.min(devicePixelRatio || 1, 2, Math.sqrt(3600000 / (width * sizeY)));
    renderer.setDrawingBufferSize(width, sizeY, density);
    overlay.width = Math.round(width * density);
    overlay.height = Math.round(sizeY * density);
    pen.setTransform(density, 0, 0, density, 0, 0);
    perspective.aspect = width / sizeY;
    perspective.updateProjectionMatrix();
    if (fitView && activeTicks.length) fit();
    else if (camera === ortho) setFrustum();
    requestDraw();
  }

  function setFrustum() {
    const scale = Math.max(2 * halfX / Math.max(1, width - Math.min(128, width * .30)),
      2 * halfY / Math.max(1, sizeY - Math.min(88, sizeY * .35)));
    ortho.right = width * scale / 2;
    ortho.left = -ortho.right;
    ortho.top = sizeY * scale / 2;
    ortho.bottom = -ortho.top;
    ortho.updateProjectionMatrix();
  }

  function fit() {
    controls.target.set(0, 0, 0);
    if (camera === ortho) {
      setFrustum();
      camera.position.set(0, 0, 100);
      camera.zoom = 1;
      camera.updateProjectionMatrix();
    } else {
      const right = new THREE.Vector3().crossVectors(up, direction).normalize();
      const vertical = new THREE.Vector3().crossVectors(direction, right);
      const tangent = Math.tan(THREE.MathUtils.degToRad(perspective.fov / 2));
      const safeHeight = Math.max(.5, 1 - 90 / sizeY);
      let distance = 0;
      const include = p => {
        const needed = Math.max(Math.abs(p.dot(right)) / ((width < 600 ? .82 : .89) * perspective.aspect),
          Math.abs(p.dot(vertical)) / safeHeight);
        distance = Math.max(distance, p.dot(direction) + needed / tangent);
      };
      for (const p of grids[registry].records) include(p.position);
      for (const t of activeTicks) include(t.pos);
      for (const x of [-halfX, halfX]) {
        include(scratch.set(x, halfZ, -halfY));
        include(scratch.set(x, -halfZ, halfY));
      }
      camera.position.copy(direction).multiplyScalar(distance);
    }
    controls.update();
  }

  function setView(next) {
    mode = next;
    camera = mode === 'perspective' ? perspective : ortho;
    controls.object = camera;
    controls.enableRotate = camera === perspective;
    rebuildGrid();
    instancesDirty = true;
    updatePlate();
    fit();
    fitView = true;
    requestDraw();
  }

  function zoom(factor) {
    fitView = false;
    if (camera === ortho) {
      camera.zoom = THREE.MathUtils.clamp(camera.zoom * factor, controls.minZoom, controls.maxZoom);
      camera.updateProjectionMatrix();
    } else {
      camera.position.sub(controls.target).multiplyScalar(1 / factor).add(controls.target);
    }
    controls.update();
    requestDraw();
  }

  function focus(point) {
    fitView = false;
    camera.position.sub(controls.target);
    if (camera === perspective) camera.position.setLength(40);
    else {
      camera.zoom = 2.4;
      camera.updateProjectionMatrix();
    }
    controls.target.copy(point.position);
    camera.position.add(controls.target);
    controls.update();
    requestDraw();
  }

  const lastTarget = new THREE.Vector3();
  let lastRadius = 0;
  function nearby(point) {
    return point.position.distanceToSquared(lastTarget) <= lastRadius ** 2;
  }

  function setPoints(records, nextLayer, nearbyOnly) {
    proximity = nearbyOnly;
    layer = nextLayer;
    if (records.length !== visible.length || records.some((p, index) => p !== visible[index])) instancesDirty = true;
    visible = records;
    updatePlate();
    onHover(null);
    requestDraw();
  }

  function project(vector, screen = scratch) {
    screen.copy(vector).project(camera);
    screen.x = (screen.x + 1) * width / 2;
    screen.y = (1 - screen.y) * sizeY / 2;
    return screen.z > -1 && screen.z < 1 && screen.x >= 0 && screen.x <= width && screen.y >= 0 && screen.y <= sizeY;
  }

  // Upload transforms only when grid, grouping or visible points change.
  // Orbit, pan and zoom affect the camera alone.
  function updateInstances() {
    const radius = camera === ortho ? .41 : registry === 'ions' ? .38 : .48;
    for (const mesh of meshes.values()) mesh.count = 0;
    for (const p of visible) {
      p.worldRadius = radius;
      if (!p.formula) continue;
      matrix.makeScale(radius, radius, radius).setPosition(p.position);
      p.instance = p.mesh.count++;
      p.mesh.setMatrixAt(p.instance, matrix);
    }
    for (const mesh of meshes.values()) {
      mesh.visible = mesh.count > 0;
      if (mesh.visible) mesh.instanceMatrix.needsUpdate = true;
    }
    instancesDirty = false;
  }

  function projectPoints() {
    camera.updateMatrixWorld();
    const focal = sizeY * camera.projectionMatrix.elements[5] / 2;
    picking.length = 0;
    for (const p of visible) {
      p.inView = project(p.position, p.screen);
      if (!p.inView) continue;
      const depth = camera === ortho ? 1 : -scratch.copy(p.position).applyMatrix4(camera.matrixWorldInverse).z;
      p.radius = p.worldRadius * focal / depth;
      picking.push(p);
    }
  }

  const boxes = [];
  function place(x, y, w, h) {
    if (x - w / 2 < 3 || x + w / 2 > width - 3 || y - h / 2 < 10 || y + h / 2 > sizeY - 6) return false;
    if (boxes.some(b => Math.abs(x - b.x) * 2 < w + b.w && Math.abs(y - b.y) * 2 < h + b.h)) return false;
    if (picking.some(p => Math.abs(x - p.screen.x) < w / 2 + p.radius && Math.abs(y - p.screen.y) < h / 2 + p.radius)) return false;
    boxes.push({ x, y, w, h });
    return true;
  }

  function tag(point, x, y, active) {
    const text = point.formula || point.xLabel + ' / ' + point.yLabel;
    pen.font = '600 ' + (active ? 14 : 12) + 'px "Be Vietnam Pro","Segoe UI",sans-serif';
    const w = Math.ceil(pen.measureText(text).width) + 18;
    const h = active ? 28 : 23;
    if (!place(x, y, w + 6, h + 7)) return false;
    boxes[boxes.length - 1].point = point;
    if (!active) {
      const side = Math.sign(y - point.screen.y);
      pen.strokeStyle = colors.grid;
      pen.lineWidth = 1;
      pen.beginPath();
      pen.moveTo(x, point.screen.y + side * (point.radius + 1));
      pen.lineTo(x, y - side * h / 2);
      pen.stroke();
    }
    pen.fillStyle = active ? '#194fae' : colors.paper;
    pen.beginPath();
    pen.roundRect(x - w / 2, y - h / 2, w, h, 6);
    pen.fill();
    pen.strokeStyle = active ? '#194fae' : colors.grid;
    pen.lineWidth = .7;
    pen.stroke();
    pen.fillStyle = active ? '#fff' : colors.ink;
    pen.fillText(text, x, y);
    return true;
  }

  function drawSelection(point) {
    const { x, y } = point.screen;
    const p = point.position;
    const marker = point.exceptionReason ? colors.danger : colors.accent;
    if (grid.visible) {
      pen.lineWidth = 1.25;
      pen.setLineDash([4, 3]);
      const guides = camera === ortho
        ? [[mode[0], p.x, -halfY, 0], [mode[1], -halfX, p.y, 0]]
        : [['x', p.x, -halfZ - .7, halfY], ['y', -halfX, -halfZ - .7, p.z], ['z', -halfX, p.y, -halfY]];
      for (const [axis, a, b, c] of guides) {
        pen.beginPath();
        pen.moveTo(x, y);
        if (camera === perspective) {
          project(scratch.set(axis === 'x' ? p.x : -halfX, axis === 'x' ? b : p.y, p.z));
          if (Math.abs(scratch.z) > 1) continue;
          pen.lineTo(scratch.x, scratch.y);
        }
        project(scratch.set(a, b, c));
        if (Math.abs(scratch.z) > 1) continue;
        pen.lineTo(scratch.x, scratch.y);
        pen.strokeStyle = colors[axis];
        pen.stroke();
      }
      pen.setLineDash([]);
    }
    pen.lineWidth = 2;
    pen.strokeStyle = marker;
    pen.beginPath();
    pen.arc(x, y, point.radius + 2, 0, 2 * Math.PI);
    pen.stroke();
    if (navigating) return;
    for (const offset of [-36, 36, -64, 64, -92, 92]) {
      if (!tag(point, x, y + offset, true)) continue;
      pen.beginPath();
      pen.moveTo(x, y + Math.sign(offset) * (point.radius + 3));
      pen.lineTo(x, y + offset - Math.sign(offset) * 14);
      pen.strokeStyle = marker;
      pen.stroke();
      break;
    }
  }

  function draw() {
    frame = 0;
    const radius = camera === perspective
      ? THREE.MathUtils.clamp(controls.getDistance() * .155, 3, 20)
      : (ortho.top - ortho.bottom) * .3 / ortho.zoom;
    const proximityChanged = !lastTarget.equals(controls.target) || Math.abs(lastRadius - radius) > .01;
    lastTarget.copy(controls.target);
    lastRadius = radius;
    if (proximity && proximityChanged) onProximityChange();
    if (!width || !sizeY) return;
    if (instancesDirty) updateInstances();
    projectPoints();
    renderer.render(scene, camera);
    pen.clearRect(0, 0, width, sizeY);
    pen.textAlign = 'center';
    pen.textBaseline = 'middle';
    boxes.length = 0;
    for (const point of picking) {
      if (!point.exceptionReason) continue;
      const { x, y } = point.screen;
      const r = point.radius * .7;
      pen.strokeStyle = colors.danger;
      pen.lineWidth = Math.min(2.5, r);
      pen.beginPath();
      pen.moveTo(x - r, y - r);
      pen.lineTo(x + r, y + r);
      pen.moveTo(x + r, y - r);
      pen.lineTo(x - r, y + r);
      pen.stroke();
    }
    if (selected?.visible && selected.inView) drawSelection(selected);
    if (!navigating && labels && !selected?.inView) {
      const sparse = picking.length <= 12;
      let budget = sparse ? 12 : Math.min(5, Math.max(2, Math.floor(width * sizeY / 220000)));
      for (const point of picking) {
        if (!budget) break;
        if (point === selected || !point.formula) continue;
        const { x, y } = point.screen;
        if (!sparse && boxes.some(b => Math.abs(x - b.x) < 156 && Math.abs(y - b.y) < 104)) continue;
        const offset = Math.max(23, Math.ceil(point.radius) + 18);
        if (tag(point, x, y - offset, false) || (sparse && tag(point, x, y + offset, false))) {
          budget--;
        }
      }
    }
    if (grid.visible) {
      pen.font = '500 11px "JetBrains Mono","Segoe UI",sans-serif';
      for (const item of activeTicks) {
        if (!project(item.pos)) continue;
        const x = scratch.x + item.dx;
        const y = scratch.y + item.dy;
        const span = pen.measureText(item.text).width + 8;
        if (!place(x, y, span, 17)) continue;
        if (selected && grids[registry][item.axis][selected[item.axis] - (item.axis === 'z' ? 1 : 0)] === item.text) {
          pen.fillStyle = colors[item.axis];
          pen.fillRect(x - span / 2, y - 9, span, 18);
          pen.fillStyle = colors.paper;
        } else pen.fillStyle = colors[item.axis];
        pen.fillText(item.text, x, y);
      }
    }
  }

  function pick(event) {
    const x = event.offsetX, y = event.offsetY;
    const tagHit = boxes.find(b => b.point && Math.abs(x - b.x) * 2 <= b.w && Math.abs(y - b.y) * 2 <= b.h);
    if (tagHit) return tagHit.point;
    let best = null;
    const tolerance = event.pointerType === 'touch' ? 18 : 11;
    let minDistance = Infinity;
    for (const point of picking) {
      const screen = point.screen;
      const distance = (screen.x - x) ** 2 + (screen.y - y) ** 2;
      if (distance > Math.max(tolerance, point.radius) ** 2) continue;
      if (distance < minDistance || (distance === minDistance && screen.z < best.screen.z)) {
        minDistance = distance;
        best = point;
      }
    }
    return best;
  }

  let pressed;
  canvas.addEventListener('pointerdown', event => {
    pressed = event.isPrimary && event.button === 0 ? [event.clientX, event.clientY] : null;
    onHover(null);
  });
  canvas.addEventListener('pointermove', event => {
    if (event.buttons || event.pointerType === 'touch') return;
    const point = pick(event);
    canvas.style.cursor = point ? 'pointer' : '';
    onHover(point, event);
  });
  canvas.addEventListener('pointerleave', () => onHover(null));
  canvas.addEventListener('pointercancel', () => { pressed = null; });
  canvas.addEventListener('pointerup', event => {
    if (pressed && Math.hypot(event.clientX - pressed[0], event.clientY - pressed[1]) < 5) onPick(pick(event));
    pressed = null;
  });
  // A click opens the inspector and resizes the plot. Keep the fit unless the camera actually moved.
  let navigating = false;
  controls.addEventListener('start', () => { navigating = true; onHover(null); });
  controls.addEventListener('end', () => { navigating = false; requestDraw(); });
  controls.addEventListener('change', () => {
    if (navigating) fitView = false;
    requestDraw();
  });
  new ResizeObserver(resize).observe(viewport);
  document.fonts.ready.then(requestDraw);
  themeChanged();
  resize();
  setRegistry('ions');

  return {
    renderer, setView, setRegistry, setGrouping, themeChanged, setPoints, nearby, zoom, focus,
    snapshot: () => picking.map(p => {
      if (p.formula) p.mesh.getMatrixAt(p.instance, matrix);
      const world = p.formula ? scratch.setFromMatrixPosition(matrix) : p.position;
      return { key: p.coordinate, x: p.screen.x, y: p.screen.y, radius: p.radius, world: world.toArray() };
    }),
    select(point) { selected = point; requestDraw(); },
    showLabels(value) { labels = value; requestDraw(); },
    showGrid(value) { grid.visible = value; requestDraw(); },
    cameraPosition() { return camera.position.toArray().map(v => Number(v.toFixed(3))); }
  };
}
