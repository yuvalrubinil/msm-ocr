// node --test src/sdk/react-native/tests/latex.test.ts
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { measure, parseLatex, spoken } from '../ts/math.ts';

const FRACTION = '\\frac{12}{36} = \\frac{\\square}{3}';
const VERTICAL = '\\begin{array}{r} 23 \\\\ + 45 \\\\ \\hline 68 \\end{array}';

test('reads the LaTeX', () => {
  assert.deepEqual(parseLatex(FRACTION).rows, [
    [
      { type: 'fraction', top: [{ type: 'text', text: '12' }], bottom: [{ type: 'text', text: '36' }] },
      { type: 'text', text: '=' },
      { type: 'fraction', top: [{ type: 'square' }], bottom: [{ type: 'text', text: '3' }] },
    ],
  ]);
  const { vertical, rows } = parseLatex(VERTICAL);
  assert.equal(vertical, true);
  assert.deepEqual(rows.map(r => (r === 'line' ? r : r.map(n => n.type === 'text' && n.text))), [['23'], ['+', '45'], 'line', ['68']]);
});

test('says it', () => {
  assert.equal(spoken(parseLatex(FRACTION)), '12/36 = _/3');
  assert.equal(spoken(parseLatex(VERTICAL)), '23 + 45 = 68');
});

test('reads mixed numbers, comparisons and ≈', () => {
  assert.deepEqual(parseLatex('2\\frac{3}{4}').rows, [[{ type: 'text', text: '2' }, { type: 'fraction', top: [{ type: 'text', text: '3' }], bottom: [{ type: 'text', text: '4' }] }]]);
  assert.deepEqual(parseLatex('\\frac{3}{4} \\bigcirc \\frac{2}{3}').rows[0][1], { type: 'circle' });
  assert.deepEqual(parseLatex('0.45 < 0.5').rows, [[{ type: 'text', text: '0.45' }, { type: 'text', text: '<' }, { type: 'text', text: '0.5' }]]);
  assert.equal(spoken(parseLatex('2\\frac{3}{4} + 1\\frac{1}{4} =')), '2 and 3/4 + 1 and 1/4 =');
  assert.equal(spoken(parseLatex('608 + 391 \\approx 1000')), '608 + 391 ≈ 1000');
  assert.equal(spoken(parseLatex('\\frac{3}{4} \\bigcirc \\frac{2}{3}')), '3/4 _ 2/3');
  assert.equal(spoken(parseLatex('2 \\times \\frac{3}{4}')), '2 × 3/4');
});

test('reads long division', () => {
  const round = parseLatex('\\begin{array}{r} 21 \\\\ 4 \\enclose{longdiv}{84} \\end{array}');
  assert.equal(round.division, 'longdiv');
  assert.deepEqual(round.rows, [[{ type: 'text', text: '21' }], [{ type: 'text', text: '4' }], [{ type: 'text', text: '84' }]]);
  assert.equal(spoken(round), '84 ÷ 4 = 21');
  assert.equal(parseLatex('\\begin{array}{r} 4 \\enclose{left,top}{8.4} \\end{array}').division, 'left');
  const right = parseLatex('\\begin{array}{rl} \\enclose{top,right}{84} & 4 \\end{array}');
  assert.equal(right.division, 'right');
  assert.deepEqual(right.rows, [[], [{ type: 'text', text: '4' }], [{ type: 'text', text: '84' }]]);
  assert.equal(spoken(right), '84 ÷ 4 = _');
  assert.ok(measure(right).height > measure(parseLatex('84 \\div 4 =')).height);
});

test('knows its size', () => {
  const [short, long] = ['1 + 2', '1 + 2 + 3 + 4'].map(s => measure(parseLatex(s)));
  assert.ok(long.width > short.width && long.height === short.height);
  assert.ok(measure(parseLatex(FRACTION)).height > short.height);
});

test('bad LaTeX is no crash', () => {
  for (const s of ['', '\\frac', '\\frac{1', '}{', '\\hline', '\\begin{array}{r}']) measure(parseLatex(s));
});
