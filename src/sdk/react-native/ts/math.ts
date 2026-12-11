// The LaTeX that the engine writes (see latex() in src/vision_pipeline/to_json/group.cpp), as a tree. Not all of LaTeX.

export type Node = { type: 'text'; text: string } | { type: 'square' } | { type: 'fraction'; top: Node[]; bottom: Node[] };
/** One line, or the rows of a vertical exercise. 'line' is the line above its answer. */
export type Math = { vertical: boolean; rows: (Node[] | 'line')[] };

const SIGNS: Record<string, string> = { '\\times': '×', '\\div': '÷', '-': '−' };

export function parseLatex(latex: string): Math {
  const tokens = latex.match(/\\(?:begin|end)\{array\}(?:\{r\})?|\\\\|\\[a-z]+|[{}]|[^\\{}\s]+/g) ?? [];
  const rows: Math['rows'] = [[]];
  let vertical = false;
  let at = 0;

  function node(token: string): Node {
    if (token === '\\square') return { type: 'square' };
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

/** For screen readers: "12/36 = _/3". */
export function spoken({ rows }: Math): string {
  const say = (nodes: Node[]): string => nodes.map(n => (n.type === 'text' ? n.text : n.type === 'square' ? '_' : `${say(n.top)}/${say(n.bottom)}`)).join(' ');
  return rows.map(r => (r === 'line' ? '=' : say(r))).join(' ');
}

/** How big it is drawn, at font size 1. A little generous, so that it never spills over. */
export function measure({ rows }: Math) {
  const row = (nodes: Node[]): number => nodes.reduce((w, n) => w + width(n) + GAP, 0);
  const width = (n: Node): number =>
    n.type === 'text' ? n.text.length * 0.64 : n.type === 'square' ? 0.8 : Math.max(row(n.top), row(n.bottom)) + 0.2;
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

export const GAP = 0.3; // between symbols
export const LINE = 1.3; // line height
