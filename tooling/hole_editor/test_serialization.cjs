// Exercise the editor's actual save functions without a browser or DOM.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const html = fs.readFileSync(path.join(__dirname, 'hole-editor.html'), 'utf8');
const context = vm.createContext({ markWorldDirty() {}, teeShift: null, activeHoleIndex: 0, courseWorld: null });
vm.runInContext(html.match(/^const METERS_PER_DEGREE_LAT = .*$/m)[0], context);
for (const name of ['r2', 'round4', 'vec3', 'zoneShape', 'holeStartRotation', 'normalizeHole', 'activeHoleStart',
                    'shiftHoleStart', 'moveTee', 'discardTeeMove', 'moveOriginToTee', 'buildJSON']) {
  const start = html.indexOf(`function ${name}(`);
  assert(start >= 0, `missing editor function ${name}`);
  const end = name === 'r2' || name === 'round4' ? html.indexOf('\n', start) : html.indexOf('\n}', start) + 2;
  assert(end > start, `missing end of editor function ${name}`);
  vm.runInContext(html.slice(start, end), context);
}

const original = {
  tee: [0, 0, 0], pin: [0, 0, 80],
  spline: { width: 18, rough_width: 24, control_points: [[0, 0, 0], [0, 0, 80]] },
  material_zones: [{
    type: 'green', outline: [[0, 70], [5, 80], [-5, 80]],
    green_stimp_feet: 9.5, source: { osm_id: 42 },
  }],
};
context.hole = structuredClone(original);
// An unrelated touch-up must not change the green's gameplay or provenance.
context.hole.pin[0] = 1.234;
const saved = JSON.parse(vm.runInContext('buildJSON()', context));
assert.equal(saved.pin[0], 1.23);
assert.deepEqual(saved.material_zones, original.material_zones);
context.hole = structuredClone(saved);
assert.deepEqual(JSON.parse(vm.runInContext('buildJSON()', context)), saved);

// A moved tee is saved as the hole's own origin, with its world start gone to
// it: every other point stays where it was on the course, turned holes too.
const onCourse = (hole, start, [x, z]) => {
  const turn = start.rotation_degrees * Math.PI / 180;
  const dx = x - hole.tee[0], dz = z - hole.tee[2];
  return [start.position[0] + dx * Math.cos(turn) - dz * Math.sin(turn),
          start.position[2] + dx * Math.sin(turn) + dz * Math.cos(turn)];
};
const near = (a, b) => a.forEach((v, i) => assert(Math.abs(v - b[i]) < 0.02, `${a} is not ${b}`));
const planted = {
  ...structuredClone(original),
  trees: [{ position: [-4, 0, 30], trunk_radius: 0.5, trunk_height: 5, leaf_radius: 3, leaf_height: 6 }],
  bushes: [{ position: [6, 0, 20], radius: 1, height: 1 }],
  source: { tee_latlon: [56.0, 10.0], tee_elevation: 58.92 },
};
planted.material_zones[0].islands = [[[0, 75], [1, 77], [-1, 77]]];
const spots = h => [[h.pin[0], h.pin[2]], ...h.spline.control_points.slice(1).map(p => [p[0], p[2]]),
  ...h.material_zones.flatMap(z => [...z.outline, ...z.islands.flat()]),
  ...[...h.trees, ...h.bushes].map(t => [t.position[0], t.position[2]])];
for (const rotation_degrees of [0, 90, 30]) {
  context.hole = structuredClone(planted);
  context.courseWorld = {
    projection: { origin_lat: 56, origin_lon: 10 },
    hole_starts: [{ hole_index: 0, position: [176.29, 0, -34.36], rotation_degrees }],
  };
  const start = context.courseWorld.hole_starts[0];
  const before = spots(planted).map(p => onCourse(planted, start, p));
  const tee = onCourse(planted, start, [24.12, 2.79]);
  vm.runInContext('moveTee(10, 0, 1); moveTee(24.12, 0, 2.79)', context);
  const moved = JSON.parse(vm.runInContext('buildJSON()', context));
  assert.deepEqual(moved.tee, [0, 0, 0]);
  near([start.position[0], start.position[2]], tee);
  spots(moved).forEach((p, i) => near(onCourse(moved, start, p), before[i]));
  const [lat, lon] = moved.source.tee_latlon;
  near([(lon - 10) * Math.cos(56 * Math.PI / 180) * 111320 + 176.29, (56 - lat) * 111320 - 34.36], tee);
  assert.equal(moved.source.tee_elevation, null);
  vm.runInContext('discardTeeMove()', context);
  near(start.position, [176.29, 0, -34.36]);
}
process.stdout.write('Hole editor serialization passed\n');
