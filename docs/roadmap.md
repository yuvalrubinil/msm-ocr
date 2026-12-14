# Roadmap

What a child writes on a grade 3–6 math worksheet, and whether msm-ocr reads it. The list comes from the Israeli curriculum (Ministry of Education yearly plans, grades 3–6). Word problems, geometry, data and measurement are left out, because they aren't written exercises.

Sorted by importance: how often the form appears on worksheets, and in how many grades. Work down the unchecked rows.

✅ reads it · 🟡 in progress · ⬜ not yet

| # | | Type | Example | Grades | Today | What's needed |
|---|---|---|---|---|---|---|
| 1 | ✅ | Horizontal `+ − × ÷` | `35 + 18 = 53`, `84 : 4 = 21` | 3–6 | Reads it | |
| 2 | ✅ | Vertical `+ −` | `3457` over `+ 2186`, line, answer | 3–5 | Reads it | |
| 3 | ✅ | Blank answer | `12 − 3 = ?`, `12 + 3 = ___` | 3–6 | Reads it | |
| 4 | ✅ | Missing number (blank operand) | `6 × ? = 42`, `? + 5 = 12`, `6 × ___ = 42`, `□ : 4 = 8` | 3–4 | Reads it: `?`, a line or a box, anywhere in the exercise | |
| 5 | ✅ | Several operations, order of operations | `4 + 3 × 5 = 19`, `20 − 2 × 3 = 14` | 3–6 | Reads it | |
| 6 | ✅ | Brackets | `2 × (4 + 9) =`, `(8 − 2) × 5 =` | 4–6 | Reads it, nested too, and around a number in a vertical exercise; `(` `)` keys in the editor | |
| 7 | ✅ | Vertical `×`, one-digit multiplier | `214` over `× 3` | 3–4 | Reads it | |
| 8 | ✅ | Long division, answer only | `84` under the bar, `4`, `21` on top | 4–5 | Reads it, divisor up to 3 digits, on the right (`84 \| 4`) or the left (`4 \| 84`, `4 ) 84`), and the check screen draws it the same way; the working underneath is ignored | |
| 9 | ✅ | Decimals | `0.26 × 2 = 0.52`, vertical too | 5–6 | Reads it | |
| 10 | ✅ | Fractions `+ − × ÷` | `2/3 × 3/4 = ?`, `5/6 − 1/3 =` | 4–6 | Reads it, with any denominators | |
| 11 | ✅ | Equal fractions, blank part | `2/8 = ?/4`, `15/45 = 3/9` | 4–5 | Reads it | |
| 12 | ✅ | A calculation as a fraction | `(16 + 4) × 18` over `6`, `25 − 5 × 3` over `41 − 9 × 4` | 5–6 | Reads it, with or without `=` | |
| 13 | ✅ | Mixed numbers | `2¾ + 1¼ =`, `1½ × 4 =` | 4–6 | Reads it: a number just left of a fraction, level with its bar, bigger than its digits or right against it. LaTeX `2\frac{3}{4}` | |
| 14 | ✅ | **Division with remainder** | `47 : 5 = 9 (2)` | 3–4 | Reads it in brackets: `47 \div 5 = 9 \; ( 2 )`, blanks too. The app's editor shows `\;` as a `;` | With ש' / שארית instead of brackets, see reading text below |
| 15 | ✅ | **Comparison** `<` `>` `=` | `3/4 ○ 2/3`, `0.45 < 0.5`, `4 × 6 ○ 25` | 3–6 | Reads it. An empty circle or box is `\bigcirc`; `< >` keys in the editor | |
| 16 | ✅ | Chains with several `=`, the distributive law | `7 × (10 + 3) = 7 × 10 + 7 × 3 = 91` | 4–6 | Reads it: a calculation on each side, blanks too (`6 × 14 = 6 × 10 + 6 × ? = ?`, `7 + 5 = 10 + ?`); the answer is the last side | |
| 17 | ✅ | Long multiplication with steps | `47` over `× 23`, two rows of partial products, total | 4–5 | Reads it: the partial products between two lines, then the total, also when the steps are printed in gray | |
| 18 | ✅ | Powers | `2³ = 8`, `10⁴` | 4 | Reads a small raised digit after a number or a `)`, inside a fraction too: `2^{3} = 8`. The app's editor shows it as `2 ^ 3`, not raised | |
| 19 | ⬜ | Percent | `25% × 80 =`, `10% of 350` | 5–6 | `%` isn't a CNN class | CNN class `%`. Mostly in word problems, so less common |
| 20 | ✅ | Negative numbers | `−3 + 5 =`, `(−5)` | 3–6 (number line), 6 | Reads it: a minus at the start, after `(`, `=` or an operator is a sign | |
| 21 | ⬜ | Long division with the working | the subtraction steps under the dividend | 4–5 | Working is ignored; only the answer is read | Only if apps need to check the steps |
| 22 | ⬜ | Ratio | `3 : 5 = 6 : 10` | 6 | `:` is read as `÷` | Hard to tell apart from division; low priority |
| 23 | ✅ | Estimation `≈` | `608 + 391 ≈ 1000`, `___ ≈ 0.43`, `7/9 ≈ ___` | 5–6 | Reads it, LaTeX `\approx`; a `≈` key in the editor | |
| 24 | ⬜ | Square brackets | `30 + 2 × [7 − 32 ÷ (5 − 1)]` | 6 | `[` `]` aren't CNN classes | CNN classes `[` `]`; grouping treats them like `( )` |
| 25 | 🟡 | **Big brackets around fractions**, fractions in fractions | `(5/12 + 1/6 + 1/3) ÷ (−7/12 − 1/3)`, `(9 ÷ 3² / (2 + 3) + 1 / (4 ÷ 2)) ÷ (1/5 + 1/2)` | 6 | Reads it in sharp photos: a tall glyph the CNN can't name, beside a fraction bar, is a bracket. Fails on the phone: in its small frames the thin bracket breaks into pieces, and so do thin digits (the `2` of `12` reads as `7` and a minus) | High priority. cv: keep thin, faint strokes in one piece. Then maybe a CNN class for tall brackets. Test on paper, not only on a screen |
| 26 | ⬜ | Repeating decimals | `0.3̄`, `0.1̄6̄` | 5–6 | Not read | A small bar over digits. Low priority |

## Order of work

1. **Big brackets around fractions** (#25): high priority. cv first, so thin strokes don't break in the phone's frames.
2. **Percent** (#19) and **square brackets** (#24): add the new CNN classes in one retrain.
3. The rest when apps ask for them.

## Far future: reading text

Reading words too, not only math: first Hebrew, then English. For instructions and word problems.

| Step | What | Why this order |
|---|---|---|
| 1 | Printed Hebrew | Fonts give all the data. Printed Hebrew letters stand apart, so cv can find them |
| 2 | Handwritten Hebrew | Hebrew handwriting is mostly separate letters too. Needs real handwriting: public sets are small and by adults, so scans of real worksheets matter most |
| 3 | Printed English | Fonts again |
| 4 | Handwritten English | The hardest: joined handwriting can't be cut into letters |

**How:**
- A separate text model, which reads a whole word or line at once, so it can use the rest of the word. The math CNN stays as it is: small, and sure of its digits.
- cv only finds the lines of text.
- Grouping decides what is math and what is text, and orders Hebrew right to left, with numbers inside it left to right.
- First, test what iOS and Android already read on the phone, in Hebrew and on children's handwriting.

**Then also:** a division's remainder written with ש' or שארית, `47 : 5 = 9 ש' 2`, like the brackets in #14.

**What makes it hard:** letters that look like digits (`ו` `1`, `ס` `0`, `l` `1`, `O` `0`, `S` `5`), and no public data of children's handwriting.

## Far future: context

**Explore a lightweight context model, such as an LSTM or a small transformer, for a richer understanding of the symbols.** It would look at each symbol together with its neighbours: where it sits in the exercise, and how the same child writes other symbols on the page. It must still be small and fast enough for a phone.
