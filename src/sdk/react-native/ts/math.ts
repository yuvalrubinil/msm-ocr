// The LaTeX that the engine writes (see latex() in src/vision_pipeline/to_json/group.cpp), as a tree. Not all of LaTeX.

/** 'circle' is the gap for a < or >, as in "3/4 ○ 2/3". */
export type Node = { type: 'text'; text: string } | { type: 'square' } | { type: 'circle' } | { type: 'fraction'; top: Node[]; bottom: Node[] };
/** One line, or the rows of a vertical exercise. 'line' is the line above its answer. */
export type Math = { vertical: boolean; rows: (Node[] | 'line')[] };

const SIGNS: Record<string, string> = { '\\times': '×', '\\div': '÷', '-': '−', '\\approx': '≈' };

export function parseLatex(latex: string): Math {
  const tokens = latex.match(/\\(?:begin|end)\{array\}(?:\{r\})?|\\\\|\\[a-z]+|[{}]|[^\\{}\s]+/g) ?? [];
  const rows: Math['rows'] = [[]];
  let vertical = false;
  let at = 0;

  function node(token: string): Node {
    if (token === '\\square') return { type: 'square' };
    if (token === '\\bigcirc') return { type: 'circle' };
    if (token === '\\frac') return { type: 'fraction', top: braces(), bottom: braces() };
    return { type: 'text', text: SIGNS[token] ?? token };
  }
  function braces(): Node[] {
    const out: Node[] = [];
    if (tokens[at] === '{') at++;
    while (at < tokens.length && tokens[at] !== '}') out.push(node(tokens[at++]));
    at++;
    return out;
  }

  while (at < tokens.length) {
    const token = tokens[at++];
    if (token.startsWith('\\begin')) vertical = true;
    else if (token.startsWith('\\end')) break;
    else if (token === '\\\\') rows.push([]);
    else if (token === '\\hline') rows.splice(rows.length - 1, 0, 'line');
    else (rows[rows.length - 1] as Node[]).push(node(token));
  }
  return { vertical, rows: rows.filter(r => r === 'line' || r.length > 0) };
}

/** For screen readers: "12/36 = _/3", "2 and 3/4". */
export function spoken({ rows }: Math): string {
  const one = (n: Node): string => (n.type === 'text' ? n.text : n.type === 'fraction' ? `${say(n.top)}/${say(n.bottom)}` : '_');
  // A number right before a fraction is a mixed number.
  const say = (nodes: Node[]): string =>
    nodes.map((n, i) => (i > 0 && n.type === 'fraction' && isNumber(nodes[i - 1]) ? 'and ' : '') + one(n)).join(' ');
  return rows.map(r => (r === 'line' ? '=' : say(r))).join(' ');
}

/** How big it is drawn, at font size 1. A little generous, so that it never spills over. */
export function measure({ rows }: Math) {
  const row = (nodes: Node[]): number => nodes.reduce((w, n) => w + width(n) + GAP, 0);
  const width = (n: Node): number =>
    n.type === 'text' ? n.text.length * 0.64 : n.type === 'fraction' ? Math.max(row(n.top), row(n.bottom)) + 0.2 : 0.8;
  let w = 0;
  let h = 0;
  for (const r of rows) {
    if (r === 'line') h += 0.2;
    else {
      w = Math.max(w, row(r));
      h += r.some(n => n.type === 'fraction') ? 2 * LINE + 0.2 : LINE;
    }
  }
  return { width: w, height: h };
}

const isNumber = (n: Node | undefined) => n?.type === 'text' && /^[\d.]+$/.test(n.text);

export const GAP = 0.3; // between symbols
export const LINE = 1.3; // line height
