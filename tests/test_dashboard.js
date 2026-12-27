// Run the generated page's actual render handlers with a small in-memory DOM.
// This regression test needs Node.js only. It does not launch a browser.
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const assert = require('node:assert/strict');
const html = fs.readFileSync(path.join(__dirname, '..', 'CrownLab_Dashboard.html'), 'utf8');
const script = html.match(/<script>([\s\S]+?)<\/script>/)[1];
const nodes = {
  n: {value: '8'}, method: {value: 'A'},
  seed: {add(option) { this.value ??= option.value; }},
  detail: {}, chart: {}, table: {}, raw: {},
  board: {
    style: {}, cells: [],
    set innerHTML(value) { assert.equal(value, ''); this.cells = []; },
    append(cell) { this.cells.push(cell); }
  }
};
const context = vm.createContext({
  document: {
    getElementById(id) { return nodes[id]; },
    createElement() { return {classList: {add() {}}}; }
  },
  Option: class { constructor(label, value) { this.value = String(value); } }
});
vm.runInContext(script, context);
const data = vm.runInContext('data', context);
const axes = new Map();
let count = 0;
for (const r of data.rows) {
  const n = Number(r.n);
  nodes.n.value = r.n;
  nodes.method.value = r.label;
  nodes.seed.value = r.seed;
  nodes.seed.onchange();
  const cells = nodes.board.cells;
  assert.equal(cells.length, n * n);
  assert.equal(cells.filter(c => c.textContent === '♛').length, n);
  r.chromosome.split(' ').forEach((y, x) => assert.equal(cells[Number(y) * n + x].textContent, '♛'));
  const status = r.solved === '1' ? 'Validated solution' : 'Unsuccessful search';
  assert.equal(nodes.detail.textContent, [status, r.best_conflicts + ' conflicts',
    r.evaluations + ' evaluations', r.reason].join(' · '));
  count++;
  const ticks = Array.from(nodes.chart.innerHTML.matchAll(/<text x="35" [^>]+>([^<]+)<\/text>/g),
    match => Number(match[1]));
  const peak = Math.max(1, ...Object.entries(data.curves).filter(([key]) => key.startsWith(n + '-'))
    .flatMap(([, trace]) => trace.map(p => p[1])));
  assert.equal(ticks[0], 0);
  assert.equal(ticks.at(-1), peak);
  assert.equal(ticks.length, Math.min(4, peak) + 1);
  assert.ok(ticks.every((v, i) => Number.isInteger(v) && (!i || v > ticks[i-1])));
  axes.set(n, ticks.join(','));
}
assert.equal(count, 200);
assert.equal(axes.size, 4);
console.log('D03 | Rendered queen coordinates and status | 200 selections | PASS');
console.log('D04 | Unique integer Y ticks with both endpoints | ' +
  Array.from(axes, ([n, ticks]) => n + '=[' + ticks + ']').join(' ') + ' | PASS');
