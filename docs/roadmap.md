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
| 8 | ✅ | Long division, answer only | `84` under the bar, `4`, `21` on top | 4–5 | Reads it, divisor up to 3 digits; the working underneath is ignored | |
| 9 | ✅ | Decimals | `0.26 × 2 = 0.52`, vertical too | 5–6 | Reads it | |
| 10 | ✅ | Fractions `+ − × ÷` | `2/3 × 3/4 = ?`, `5/6 − 1/3 =` | 4–6 | Reads it, with any denominators | |
| 11 | ✅ | Equal fractions, blank part | `2/8 = ?/4`, `15/45 = 3/9` | 4–5 | Reads it | |
| 12 | ✅ | A calculation as a fraction | `(16 + 4) × 18` over `6`, `25 − 5 × 3` over `41 − 9 × 4` | 5–6 | Reads it, with or without `=` | |
| 13 | ⬜ | **Mixed numbers** | `2¾ + 1¼ =`, `1½ × 4 =` | 4–6 | A whole number and a fraction, read apart | Grouping only: a number just left of a fraction, level with its bar. LaTeX `2\frac{3}{4}`, editor and drawing |
| 14 | ⬜ | **Division with remainder** | `47 : 5 = 9 (2)`, `47 : 5 = 9 ש' 2` | 3–4 | The remainder is left out: `47 ÷ 5 = 9` | Grouping: `( )` or a small gap after the answer is the remainder. Ignore the letters ש' / שארית. LaTeX for it |
| 15 | ⬜ | **Comparison** `<` `>` `=` | `3/4 ○ 2/3`, `0.45 < 0.5`, `4 × 6 ○ 25` | 3–6 | Dropped: `<` and `>` aren't CNN classes | CNN classes `<` `>` (and maybe a blank circle). Grouping `a ○ b`, editor keys |
| 16 | ⬜ | Chains with several `=`, the distributive law | `7 × (10 + 3) = 7 × 10 + 7 × 3 = 91` | 4–6 | Only a single number may follow `=` | Grouping: accept an expression on each side |
| 17 | ⬜ | Long multiplication with steps | `47` over `× 23`, two rows of partial products, total | 4–5 | Listed as "not yet" | Vertical rule: skip or keep the partial-product rows, like the long-division working |
| 18 | ⬜ | Powers | `2³ = 8`, `10⁴` | 4 | Wrong: the small 3 is read as a digit, `23 = 8` | Grouping only: a small, raised digit after a number. LaTeX `2^{3}` |
| 19 | ⬜ | Percent | `25% × 80 =`, `10% of 350` | 5–6 | `%` isn't a CNN class | CNN class `%`. Mostly in word problems, so less common |
| 20 | ⬜ | Negative numbers | `−3 + 5 =`, `(−5)` | 3–6 (number line), 6 | The leading minus is lost: `3 + 5 = 2` | Grouping: a minus at the start, after `(` or after an operator, is a sign |
| 21 | ⬜ | Long division with the working | the subtraction steps under the dividend | 4–5 | Working is ignored; only the answer is read | Only if apps need to check the steps |
| 22 | ⬜ | Ratio | `3 : 5 = 6 : 10` | 6 | `:` is read as `÷` | Hard to tell apart from division; low priority |
| 23 | ⬜ | Repeating decimals, estimation `≈` | `0.3̄`, `608 + 391 ≈ 1000` | 5–6 | Not read | Low priority |
| 24 | ⬜ | Square brackets | `30 + 2 × [7 − 32 ÷ (5 − 1)]` | 6 | `[` `]` aren't CNN classes | CNN classes `[` `]`; grouping treats them like `( )` |
| 25 | ⬜ | Fractions in fractions, fractions in brackets | `(9 ÷ 3² / (2 + 3) + 1 / (4 ÷ 2)) ÷ (1/5 + 1/2)` | 6 | Only the small fractions are read, without their tops | Grouping: fractions inside a calculation fraction |

## Order of work

1. **Mixed numbers** (#13), **remainder** (#14) and **several `=`** (#16): grouping only, no retraining.
2. **Comparisons** (#15) and **percent** (#19): both need new CNN classes, so add them in one retrain.
3. The rest when apps ask for them.
