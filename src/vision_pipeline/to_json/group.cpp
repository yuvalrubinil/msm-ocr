#include "to_json/group.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <map>

namespace mathocr {

namespace {

const double kRad = 3.14159265358979 / 180;

bool isDigit(char c) { return c >= '0' && c <= '9'; }

double median(std::vector<double> v, double otherwise) {
    if (v.empty()) return otherwise;
    std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end());
    return v[v.size() / 2];
}

// One element of a horizontal exercise: a symbol, or a whole fraction.
struct Item {
    char ch;  // like Token::ch, plus 'F' fraction and '_' blank answer line
    double x, y, w, h;
    std::vector<int> tokens;
    std::string text;           // of a fraction, as an operand: "2/8", or "((16+4)*18)/6"
    std::string top, bottom;    // of a fraction: "_" if blank; a calculation such as "(16+4)*18"
    bool calculation = false;   // a fraction with a calculation on top or below
    std::string whole;          // of a mixed number: the 2 of 2¾
    double right() const { return x + w; }
    double cx() const { return x + w / 2; }
    double cy() const { return y + h / 2; }
};

class Grouper {
public:
    // "≈" is grouped like "=", and written as \approx. An unsure < > ≈ is a scribble more often than a sign:
    // on the benchmark, real ones are over .9 sure and scribbles under .3.
    explicit Grouper(const std::vector<Token>& tokens) : t(tokens), used(tokens.size(), false), approx(tokens.size(), false) {
        for (size_t i = 0; i < t.size(); i++) {
            if ((t[i].ch == '<' || t[i].ch == '>' || t[i].ch == '~') && t[i].confidence < .6) t[i].ch = '#';
            if (t[i].ch == '~') t[i].ch = '=', approx[i] = true;
        }
    }

    std::vector<Exercise> run() {
        std::vector<double> heights, tilts;
        for (const Token& k : t)
            if (isDigit(k.ch)) heights.push_back(k.h);
        if (heights.empty()) return {};
        H = median(heights, 40);
        for (const Token& k : t)
            if (k.ch == '-' && k.w > 2 * H) tilts.push_back(k.angle);
        tilt = std::tan(median(tilts, 0) * kRad);
        tallBrackets();
        divisions();
        verticals();
        horizontals();
        std::sort(out.begin(), out.end(), [&](const Exercise& a, const Exercise& b) {
            int ra = int(a.box.y / (H * 2)), rb = int(b.box.y / (H * 2));
            return ra != rb ? ra < rb : a.box.x < b.box.x;
        });
        return out;
    }

private:
    std::vector<Token> t;
    std::vector<bool> used, approx;
    std::vector<Exercise> out;
    std::map<int, char> bars;  // bars that aren't a minus: '_' a line, '/' a fraction bar
    double H = 40, tilt = 0;  // digit height; the page's slope

    // Brackets around fractions are as tall as the fractions, a shape the CNN doesn't know: a tall, thin glyph it
    // couldn't name, beside a fraction bar. A "(" if the bar is on its right, a ")" if on its left.
    void tallBrackets() {
        for (Token& k : t) {
            bool tall = k.h > H * 2.4 && k.h < H * 4.5 && k.w < k.h * .35;
            if (!tall || (k.ch != '#' && k.confidence > .6)) continue;
            double mid = k.y + k.h / 2, left = H * 9, right = H * 9;
            for (const Token& b : t) {
                if (b.ch != '-' || b.w < H * .6 || std::abs(b.y + b.h / 2 - mid) > k.h * .25) continue;
                double after = b.x - (k.x + k.w), before = k.x - (b.x + b.w);
                if (after > -k.w * .5 && after < right) right = after;
                if (before > -k.w * .5 && before < left) left = before;
            }
            if (std::min(left, right) > H * 2.5) continue;
            k.ch = right < left ? '(' : ')', k.confidence = std::max(k.confidence, .9f);
        }
    }

    double cx(int i) const { return t[i].x + t[i].w / 2; }
    double cy(int i) const { return t[i].y + t[i].h / 2; }
    // Could be part of a number: digits, a '/' that may be a 1, or something the CNN couldn't name.
    bool numberish(int i, double h) const {
        const Token& k = t[i];
        if (used[i]) return false;
        if (isDigit(k.ch)) return k.h > h * .55;
        if (k.ch == '/') return !k.sure && k.h > h * .5;
        return k.ch == '#' && k.h > h * .6 && k.h < h * 1.6 && k.w < h * 1.2 && k.digitConfidence > .1;
    }
    char digitOf(int i) const { return isDigit(t[i].ch) ? t[i].ch : t[i].ch == '/' ? '1' : t[i].digit; }
    float confidenceOf(int i) const { return isDigit(t[i].ch) || t[i].ch != '#' ? t[i].confidence : t[i].digitConfidence; }

    std::string number(const std::vector<int>& row) const {
        std::string s;
        bool point = false;
        for (size_t k = 0; k < row.size(); k++) {
            s += digitOf(row[k]);
            if (!point && k + 1 < row.size() && pointBetween(row[k], row[k + 1], row.size() - k - 1 == 3)) point = true, s += '.';
        }
        return s;
    }

    // In tiny print a comma looks like a dot, but a tall one. It only counts with three digits after it.
    static bool tall(double w, double h) { return h > w * 1.6; }

    // Is there a decimal point between two digits? A dot at the bottom; commas only separate thousands.
    bool pointBetween(int a, int b, bool thousands) const {
        double h = (t[a].h + t[b].h) / 2, end = t[a].x + t[a].w, low = (t[a].y + t[a].h + t[b].y + t[b].h) / 2;
        if (t[b].x - end > h * 1.3) return false;
        for (int i = 0; i < int(t.size()); i++) {
            if (used[i] || t[i].ch != '.' || (thousands && tall(t[i].w, t[i].h)) || t[i].h < h * .06 || t[i].h > h * .5) continue;
            if (cx(i) > end - h * .15 && cx(i) < t[b].x + h * .15 && cy(i) > low - h * .28 && cy(i) < low + h * .25) return true;
        }
        return false;
    }

    // ---------- long division ----------
    //
    //      21                21                 21
    //   -----+           +-----              -------
    //     84 | 4       4 | 84             4 ) 84
    //   - 8              the line's right or left end meets the bar, or a round one
    //                    under it, the working, which is left out

    struct Division {
        int line, bar;
        double h, barU;
        bool left = false, round = false;  // the divisor is left of the bar; the bar is a ) as in 4)84
        std::vector<int> dividend, divisor, answer;
    };

    void divisions() {
        std::vector<Division> all;
        double u, v;
        for (int line = 0; line < int(t.size()); line++) {
            if (t[line].ch != '-' || t[line].w < H * .9 || std::abs(t[line].angle) > 22) continue;
            const double half = t[line].w / 2;
            std::vector<double> near;
            for (int i = 0; i < int(t.size()); i++) {
                place(line, i, u, v);
                if (isDigit(t[i].ch) && std::abs(u) < half && v > 0 && v < 2 * H) near.push_back(t[i].h);
            }
            Division d{line, -1, std::max(H * .4, median(near, H)), 0, false, false, {}, {}, {}};
            const double h = d.h;
            // The bar may be read as a 1, a slash, a ) or anything else. Unlike a 1, it starts right at the line.
            // At the left end it must also be taller than a digit, or the 1 of a fraction's 12 would be one.
            double best = 1e9;
            for (int i = 0; i < int(t.size()); i++) {
                const Token& k = t[i];
                if (used[i] || k.w > k.h * .5 || k.h < h * .9 || k.h > h * 4) continue;
                place(line, i, u, v);
                double top = v - k.h / 2;
                bool right = std::abs(u - half) <= h * .7, left = std::abs(u + half) <= h * .7 && k.h > h * 1.25;
                if ((!right && !left) || std::abs(top) > h * .35) continue;
                // Of two candidates the longer one, such as before the 1 of a 14.
                double score = std::abs(top) - k.h;
                if (score < best) best = score, d.bar = i, d.barU = u, d.left = !right;
            }
            if (d.bar < 0 || subtractsAbove(line, h)) continue;
            d.round = d.left && (t[d.bar].ch == ')' || t[d.bar].w > h * .3);
            // The dividend: the row under the line, on the bar's side.
            auto beyond = [&](double u) { return d.left ? u < d.barU || u > half + h * .4 : u > d.barU || u < -half - h * .4; };
            std::vector<std::pair<double, int>> found;
            double rowV = h * 1.7;
            for (int pass = 0; pass < 2; pass++)
                for (int i = 0; i < int(t.size()); i++) {
                    if (i == d.bar || !numberish(i, h)) continue;
                    place(line, i, u, v);
                    if (beyond(u) || v < h * .2) continue;
                    if (pass == 0) rowV = std::min(rowV, v);
                    else if (v < rowV + h * .55 && rowV < h * 1.6) found.push_back({u, i});
                }
            std::sort(found.begin(), found.end());
            for (auto& f : found) d.dividend.push_back(f.second);
            if (d.dividend.empty() || std::abs(d.barU - (d.left ? found.front() : found.back()).first) > h * 2) continue;
            // The divisor: on the other side of the bar, the nearest first.
            found.clear();
            for (int i = 0; i < int(t.size()); i++) {
                if (i == d.bar || !numberish(i, h)) continue;
                place(line, i, u, v);
                if ((d.left ? u < d.barU : u > d.barU) && std::abs(v - rowV) < h * .65) found.push_back({std::abs(u - d.barU), i});
            }
            std::sort(found.begin(), found.end());
            const Token& b = t[d.bar];
            double end = d.left ? b.x : b.x + b.w;
            for (auto& f : found) {
                const Token& k = t[f.second];
                double gap = d.left ? end - (k.x + k.w) : k.x - end;
                if (d.divisor.size() == 3 || gap > h * (d.divisor.empty() ? 1.1 : .85)) break;
                d.divisor.push_back(f.second);
                end = d.left ? k.x : k.x + k.w;
            }
            if (d.left) std::reverse(d.divisor.begin(), d.divisor.end());
            if (d.divisor.empty() || d.divisor.size() > d.dividend.size()) continue;  // stray text, if the divisor is longer
            for (int i : d.dividend) used[i] = true;
            for (int i : d.divisor) used[i] = true;
            used[line] = used[d.bar] = true;
            all.push_back(d);
        }
        for (Division& d : all) {
            double mid, end;
            auto above = row(d.line, d.h, 0, -1, d.h * 1.7, mid);
            place(d.line, d.dividend.back(), end, v);
            if (!above.empty()) place(d.line, above.back(), u, v);
            if (above.empty() || above.size() > d.dividend.size() || std::abs(u - end) > d.h * 1.3) continue;
            d.answer = above;
            for (int i : d.answer) used[i] = true;
        }
        for (Division& d : all) emit(d);
    }

    // "+", "-" or "*" left of two rows above the line: it's a vertical exercise.
    bool subtractsAbove(int line, double h) const {
        for (int i = 0; i < int(t.size()); i++) {
            const Token& k = t[i];
            double u, v;
            place(line, i, u, v);
            bool op = k.ch == '+' || k.ch == '*' || (k.ch == '-' && k.w < h * 1.1);
            if (op && i != line && u < -t[line].w / 2 + h * .8 && u > -t[line].w / 2 - h && v < -h * .3 && v > -h * 2.6) return true;
        }
        return false;
    }

    // Everything written under a division, if there's a subtraction there.
    std::vector<int> working(const Division& d) const {
        double half = t[d.line].w / 2, u, v, top, bottom = 0;
        double left = d.left ? d.barU - d.h * .5 : -half - d.h * 1.5, right = d.left ? half + d.h * 1.5 : d.barU + d.h * .5;
        place(d.line, d.dividend[0], u, top);
        bottom = top + d.h * .5;
        std::vector<int> found;
        std::vector<bool> taken = used;
        bool line = false;
        for (bool more = true; more;) {
            more = false;
            for (int i = 0; i < int(t.size()); i++) {
                if (taken[i]) continue;
                place(d.line, i, u, v);
                double half = t[i].ch == '-' ? 0 : t[i].h / 2;
                if (u < left || u > right || v < top + d.h * .5 || v - half > bottom + d.h) continue;
                taken[i] = more = true;
                found.push_back(i);
                bottom = std::max(bottom, v + half);
                line = line || (t[i].ch == '-' && t[i].w > d.h * .7);
            }
        }
        return line ? found : std::vector<int>{};
    }

    void emit(const Division& d) {
        Exercise x;
        x.layout = "long division";
        x.operands = {number(d.dividend), number(d.divisor)};
        x.operators = {"/"};
        x.answer = number(d.answer);
        bars[d.line] = '_';
        x.parts = {numberPart(d.dividend), {Part::Operator, "/", "", "", boxOf({d.bar})}, numberPart(d.divisor), {Part::Equals, "", "", "", boxOf({d.line})}};
        if (d.answer.empty()) x.parts.push_back({Part::Blank, "", "", "", boxOf({d.line})});
        else x.parts.push_back(numberPart(d.answer));
        std::vector<int> all = d.dividend, extra = working(d);
        all.insert(all.end(), d.divisor.begin(), d.divisor.end());
        all.insert(all.end(), d.answer.begin(), d.answer.end());
        finish(x, all);
        out.back().latex = divisionLatex(d, out.back());
        all.insert(all.end(), {d.line, d.bar});
        for (int i : extra) used[i] = true, all.push_back(i);
        out.back().box = boxOf(all);
    }

    // As MathJax writes it, with its enclose extension: the answer above, the bar the way it's drawn.
    //   4)84    \begin{array}{r} 21 \\ 4 \enclose{longdiv}{84} \end{array}
    //   4|84    \begin{array}{r} 21 \\ 4 \enclose{left,top}{84} \end{array}
    //   84|4    \begin{array}{rl} 21 & \\ \enclose{top,right}{84} & 4 \end{array}
    // Without an answer, there's no row for it.
    static std::string divisionLatex(const Division& d, const Exercise& x) {
        const std::string& dividend = x.operands[0], divisor = x.operands[1];
        std::string answer = x.answer.empty() ? "" : " " + x.answer + (d.left ? " \\\\" : " & \\\\");
        if (!d.left) return "\\begin{array}{rl}" + answer + " \\enclose{top,right}{" + dividend + "} & " + divisor + " \\end{array}";
        return "\\begin{array}{r}" + answer + " " + divisor + " \\enclose{" + (d.round ? "longdiv" : "left,top") + "}{" + dividend + "} \\end{array}";
    }

    // ---------- vertical ----------

    struct Vertical {
        int line = -1, op = -1;
        double h = 0;                        // digit height around here
        std::vector<std::vector<int>> rows;  // bottom row first
        std::vector<std::pair<int, int>> brackets;  // around each row: "(" and ")", or -1
        std::vector<int> answer;
        bool unknown = false;                // the answer is a "?"
        int line2 = -1;                      // a long multiplication's second line, under its partial products
        std::vector<std::vector<int>> partials;  // top first
    };

    // Position relative to the middle of a line: along it, and down from it.
    void place(int line, int i, double& u, double& v) const {
        double dx = cx(i) - cx(line), dy = cy(i) - cy(line), a = t[line].angle * kRad;
        u = dx * std::cos(a) + dy * std::sin(a);
        v = dy * std::cos(a) - dx * std::sin(a);
    }

    // The number row nearest to height `from`, going up (-1) or down (+1). Sorted left to right.
    std::vector<int> row(int line, double h, double from, int way, double reach, double& mid, double slackLeft = .25) const {
        std::vector<int> found;
        int seed = -1;
        double best = reach, u, v, seedV = 0;
        for (int i = 0; i < int(t.size()); i++) {
            if (!numberish(i, h)) continue;
            place(line, i, u, v);
            if (u > t[line].w / 2 + h * .25 || u < -t[line].w / 2 - h * .25) continue;
            double d = (v - from) * way;
            if (d > h * .2 && d < best) best = d, seed = i, seedV = v;
        }
        if (seed < 0) return found;
        std::vector<std::pair<double, int>> sorted;
        double sum = 0;
        for (int i = 0; i < int(t.size()); i++) {
            if (!numberish(i, h)) continue;
            place(line, i, u, v);
            if (u > t[line].w / 2 + h * .25 || u < -t[line].w / 2 - h * slackLeft || std::abs(v - seedV) > h * .55 || (v - from) * way < h * .2) continue;
            sorted.push_back({u, i});
            sum += v;
        }
        std::sort(sorted.begin(), sorted.end());
        mid = sum / sorted.size();
        // A digit far from the others is a label.
        for (auto& s : sorted) found.push_back(s.second);
        while (found.size() > 1 && cx(found[1]) - cx(found[0]) > h * 2.3) found.erase(found.begin());
        return found;
    }

    void verticals() {
        std::vector<Vertical> all;
        std::vector<int> lines;
        for (int i = 0; i < int(t.size()); i++)
            if (t[i].ch == '-' && t[i].w > H * 1.1 && std::abs(t[i].angle) < 22 && !isBlank(i)) lines.push_back(i);
        std::sort(lines.begin(), lines.end(), [&](int a, int b) { return cy(a) < cy(b); });
        for (int line : lines) {
            if (used[line]) continue;
            Vertical e;
            e.line = line;
            std::vector<double> near;
            for (int i = 0; i < int(t.size()); i++) {
                double u, v;
                place(line, i, u, v);
                if (isDigit(t[i].ch) && std::abs(u) < t[line].w / 2 && v < 0 && v > -4 * H) near.push_back(t[i].h);
            }
            double h = e.h = std::max(H * .4, median(near, H)), m1, m2, u, v;
            auto r1 = row(line, h, 0, -1, h * 1.9, m1);
            if (r1.empty()) continue;
            auto r2 = row(line, h, m1 - h * .35, -1, h * 2, m2);
            if (r2.empty()) continue;
            double left = 1e9;
            for (int i : r1) place(line, i, u, v), left = std::min(left, u);
            double best = -1;
            for (int i = 0; i < int(t.size()); i++) {
                const Token& k = t[i];
                bool op = k.ch == '+' || k.ch == '*' || (k.ch == '/' && k.sure) || (k.ch == '-' && k.w < h * 1.4);
                if (used[i] || !op || i == line) continue;
                place(line, i, u, v);
                if (u >= left || u < -t[line].w / 2 - h || v > m1 + h * .8 || v < m2 - h * .6) continue;
                double score = k.confidence - .3 * std::abs(v - m1) / h;
                if (e.op < 0 || score > best) best = score, e.op = i;
            }
            if (e.op < 0) continue;
            e.rows = {r1, r2};
            e.brackets = {bracketsAround(r1, h), bracketsAround(r2, h)};
            used[line] = used[e.op] = true;
            for (auto& r : e.rows)
                for (int i : r) used[i] = true;
            all.push_back(e);
        }
        // Only now that every operand is taken, whatever is left under a line is its answer.
        for (Vertical& e : all) {
            double mid;
            if (longMultiplication(e)) continue;
            e.answer = row(e.line, e.h, 0, 1, e.h * 1.5, mid, 1.3);
            if (!e.answer.empty() && !belongs(e, e.answer)) e.answer.clear();
            for (int i : e.answer) used[i] = true;
            for (int i = 0; i < int(t.size()) && e.answer.empty(); i++) {
                double u, v;
                place(e.line, i, u, v);
                if (!used[i] && t[i].ch == '?' && std::abs(u) < t[e.line].w / 2 && v > 0 && v < e.h * 1.6) used[i] = e.unknown = true;
            }
        }
        // More than two numbers to add: rows further up, equally spaced.
        for (Vertical& e : all) {
            while (t[e.op].ch == '+') {
                double top = middle(e.line, e.rows.back()), space = middle(e.line, e.rows[0]) - middle(e.line, e.rows[1]), mid;
                auto more = row(e.line, e.h, top - e.h * .35, -1, e.h * 2, mid);
                if (more.empty() || std::abs(top - mid - space) > space * .15 || !belongs(e, more)) break;
                for (int i : more) used[i] = true;
                e.rows.push_back(more);
                e.brackets.push_back(bracketsAround(more, e.h));
            }
            emit(e);
        }
    }

    //      47
    //    × 23     A multiplier of two digits or more: under the line, a partial product for each digit, then a
    //    ----     second line and the total.
    //     141
    //     940
    //    ----
    //    1081
    bool longMultiplication(Vertical& e) {
        if (t[e.op].ch != '*' || e.rows[0].size() < 2) return false;
        const double h = e.h, half = t[e.line].w / 2;
        double u, v, end;
        place(e.line, e.rows[0].back(), end, v);
        // The second line: level, below, and ending where the first one does or the numbers do.
        int line2 = -1;
        double best = h * 1.8 * (e.rows[0].size() + 1);
        for (int i = 0; i < int(t.size()); i++) {
            if (used[i] || t[i].ch != '-' || t[i].w < h * 1.5 || std::abs(t[i].angle - t[e.line].angle) > 8) continue;
            place(e.line, i, u, v);
            double right = u + t[i].w / 2;
            if (v > h * 1.2 && v < best && (std::abs(right - half) < h * 1.2 || std::abs(right - end) < h * 1.2)) best = v, line2 = i;
        }
        if (line2 < 0) return false;
        // Rows between the lines, top first.
        std::vector<std::vector<int>> partials;
        double from = 0, mid;
        for (;;) {
            auto r = row(e.line, h, from, 1, h * 1.9, mid, 1.3);
            if (r.empty() || mid > best - h * .4) break;
            partials.push_back(r);
            from = mid + h * .35;
        }
        if (partials.size() < 2 || partials.size() > e.rows[0].size()) return false;
        e.line2 = line2, e.partials = partials;
        used[line2] = true;
        for (auto& r : partials)
            for (int i : r) used[i] = true;
        e.answer = row(line2, h, 0, 1, h * 1.5, mid, 1.3);
        for (int i : e.answer) used[i] = true;
        return true;
    }

    // A "(" right before a row and a ")" right after it, level with it: "+ (18)". Both, or neither.
    std::pair<int, int> bracketsAround(const std::vector<int>& r, double h) {
        const Token &first = t[r.front()], &last = t[r.back()];
        double top = 1e9, bottom = -1e9;
        for (int i : r) top = std::min(top, t[i].y), bottom = std::max(bottom, t[i].y + t[i].h);
        double mid = (top + bottom) / 2;
        auto find = [&](char c) {
            int best = -1;
            double least = h * .8;
            for (int i = 0; i < int(t.size()); i++) {
                if (used[i] || t[i].ch != c || t[i].h < h * .7 || std::abs(cy(i) - mid) > h * .45) continue;
                double gap = c == '(' ? first.x - t[i].x - t[i].w : t[i].x - last.x - last.w;
                if (gap > -h * .3 && gap < least) least = gap, best = i;
            }
            return best;
        };
        int open = find('('), close = find(')');
        if (open < 0 || close < 0) return {-1, -1};
        used[open] = used[close] = true;
        return {open, close};
    }

    // Does this row end where the line's numbers end, with nothing beside it that makes it part of something else?
    bool belongs(const Vertical& e, const std::vector<int>& r) const {
        double u, v, end, bracket = 1e9, top = 1e9, bottom = -1e9, left = 1e9, right = -1e9;
        place(e.line, e.rows[0].back(), end, v);
        if (e.brackets[0].second >= 0) place(e.line, e.brackets[0].second, bracket, v);  // or it ends under the ")"
        place(e.line, r.back(), u, v);
        if (std::abs(u - end) > e.h * .6 && std::abs(u - bracket) > e.h * .6) return false;
        for (int i : r) {
            left = std::min(left, t[i].x), right = std::max(right, t[i].x + t[i].w);
            top = std::min(top, t[i].y), bottom = std::max(bottom, t[i].y + t[i].h);
        }
        for (int i = 0; i < int(t.size()); i++) {
            if (used[i] || std::find(r.begin(), r.end(), i) != r.end()) continue;
            const Token& k = t[i];
            bool beside = cy(i) > top && cy(i) < bottom && k.x < right + e.h * 1.3 && k.x + k.w > left - e.h * 1.3;
            bool op = k.ch == '+' || k.ch == '*' || k.ch == '=' || k.ch == '/' || (k.ch == '-' && k.w < e.h * 1.4);
            // A bar just below: the top of a fraction, or an operand of the next exercise.
            bool under = k.ch == '-' && cy(i) > bottom - e.h * .1 && cy(i) < bottom + e.h * .7 && cx(i) > left - e.h * .4 && cx(i) < right + e.h * .4;
            bool over = k.ch == '-' && cy(i) < top + e.h * .1 && cy(i) > top - e.h * .7 && cx(i) > left - e.h * .4 && cx(i) < right + e.h * .4;
            if ((beside && op) || under || over) return false;
        }
        return true;
    }

    double middle(int line, const std::vector<int>& r) const {
        double sum = 0, u, v;
        for (int i : r) place(line, i, u, v), sum += v;
        return sum / r.size();
    }

    Box boxOf(const std::vector<int>& tokens) const {
        double x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
        for (int i : tokens) {
            const Token& k = t[i];
            x0 = std::min(x0, k.x), y0 = std::min(y0, k.y), x1 = std::max(x1, k.x + k.w), y1 = std::max(y1, k.y + k.h);
        }
        return {int(x0), int(y0), int(x1 - x0), int(y1 - y0)};
    }

    Part numberPart(const std::vector<int>& row) const { return {Part::Number, number(row), "", "", boxOf(row)}; }

    void emit(const Vertical& e) {
        Exercise x;
        x.layout = "vertical";
        bars[e.line] = '_';
        std::vector<int> all;
        for (size_t r = e.rows.size(); r--;) {
            auto [open, close] = e.brackets[r];
            x.operands.push_back(open < 0 ? number(e.rows[r]) : "(" + number(e.rows[r]) + ")");
            if (r + 1 < e.rows.size()) x.parts.push_back({Part::Operator, std::string(1, t[e.op].ch), "", "", boxOf({e.op})});
            if (open >= 0) x.parts.push_back({Part::Bracket, "(", "", "", boxOf({open})});
            x.parts.push_back(numberPart(e.rows[r]));
            if (open >= 0) x.parts.push_back({Part::Bracket, ")", "", "", boxOf({close})});
            if (r == 0) all.push_back(e.op);
            if (open >= 0) all.push_back(open), all.push_back(close);
            all.insert(all.end(), e.rows[r].begin(), e.rows[r].end());
        }
        x.operators.assign(x.operands.size() - 1, std::string(1, t[e.op].ch));
        x.answer = number(e.answer);
        x.parts.push_back({Part::Equals, "", "", "", boxOf({e.line})});
        if (e.line2 >= 0) {
            bars[e.line2] = '_';
            for (auto& r : e.partials) x.parts.push_back(numberPart(r)), all.insert(all.end(), r.begin(), r.end());
            x.parts.push_back({Part::Equals, "", "", "", boxOf({e.line2})});
            all.push_back(e.line2);
        }
        if (!e.answer.empty()) x.parts.push_back(numberPart(e.answer));
        all.push_back(e.line);
        all.insert(all.end(), e.answer.begin(), e.answer.end());
        finish(x, all);
    }

    // "(16+4)*18" as LaTeX: "( 16 + 4 ) \times 18". A number stays as it is.
    static std::string calculationLatex(const std::string& v) {
        std::string s, number;
        auto add = [&](const std::string& w) { s += (s.empty() ? "" : " ") + w; };
        for (size_t i = 0; i < v.size(); i++) {
            char c = v[i];
            if (isDigit(c) || c == '.') { number += c; continue; }
            if (c == '^') {  // an exponent: "3^2" is 3^{2}
                std::string e;
                while (i + 1 < v.size() && isDigit(v[i + 1])) e += v[++i];
                if (!number.empty()) add(number), number.clear();
                s += "^{" + e + "}";
                continue;
            }
            if (!number.empty()) add(number), number.clear();
            add(c == '*' ? "\\times" : c == '/' ? "\\div" : c == '_' ? "\\square" : std::string(1, c));
        }
        if (!number.empty()) add(number);
        return s;
    }

    // A calculation in a fraction's text gets brackets: "((16+4)*18)/6".
    static std::string wrap(const std::string& v) { return v.find_first_of("+-*/(") == std::string::npos ? v : "(" + v + ")"; }

    static std::string latex(const Exercise& x) {
        auto op = [](const std::string& v) { return v == "*" ? "\\times" : v == "/" ? "\\div" : v; };
        auto orBlank = [](const std::string& v) { return v.empty() ? std::string("\\square") : calculationLatex(v); };
        std::string s;
        if (x.layout == "vertical") {
            // Numbers one above the other, lined up on the right.
            s = "\\begin{array}{r}";
            for (size_t i = 0; i < x.parts.size(); i++) {
                const Part& p = x.parts[i];
                bool below = i > 0 && x.parts[i - 1].type == Part::Number && p.type == Part::Number;  // partial products
                if (p.type == Part::Equals) s += " \\\\ \\hline";
                else if (p.type == Part::Operator) s += " \\\\ " + op(p.value);
                else s += (below ? " \\\\ " : " ") + p.value;
            }
            return s + " \\end{array}";
        }
        for (const Part& p : x.parts) {
            if (!s.empty() && p.type != Part::Power) s += " ";
            switch (p.type) {
                case Part::Number: s += p.value; break;
                case Part::Fraction: s += p.value + "\\frac{" + orBlank(p.numerator) + "}{" + orBlank(p.denominator) + "}"; break;
                case Part::Operator: s += op(p.value); break;
                case Part::Equals: s += p.value == "~" ? "\\approx" : "="; break;
                case Part::Compare: s += p.value.empty() ? "\\bigcirc" : p.value; break;
                case Part::Blank: s += "\\square"; break;
                case Part::Bracket: s += p.value; break;
                case Part::Power: s += "^{" + p.value + "}"; break;
                case Part::Remainder: s += "\\; ( " + (p.value.empty() ? std::string("\\square") : p.value) + " )"; break;
            }
        }
        return s;
    }

    void finish(Exercise& x, const std::vector<int>& tokens) {
        for (size_t i = 0; i < x.parts.size(); i++) {
            const Part& p = x.parts[i];
            auto orBlank = [](const std::string& v) { return v.empty() ? std::string("_") : v; };
            if (i > 0 && p.type == Part::Number && x.parts[i - 1].type == Part::Number) x.text += "+";  // partial products
            x.text += p.type == Part::Equals ? (p.value == "~" ? "~" : "=") : p.type == Part::Compare ? (p.value.empty() ? "?" : p.value) : p.type == Part::Blank ? "_" : p.type == Part::Power ? "^" + p.value : p.type == Part::Remainder ? "(" + orBlank(p.value) + ")" : p.type == Part::Fraction ? (p.value.empty() ? "" : p.value + " ") + wrap(orBlank(p.numerator)) + "/" + wrap(orBlank(p.denominator)) : p.value;
        }
        x.latex = latex(x);
        x.confidence = 1;
        for (int i : tokens) {
            const Token& k = t[i];
            x.confidence = std::min(x.confidence, confidenceOf(i));
            char c = k.ch == '#' ? k.digit : k.ch;
            if (c == '-' && bars.count(i)) c = bars.at(i);
            x.symbols.push_back({std::string(1, c), {int(k.x), int(k.y), int(k.w), int(k.h)}, confidenceOf(i)});
        }
        x.box = boxOf(tokens);
        out.push_back(std::move(x));
    }

    // ---------- horizontal ----------

    // A long line next to "=" is a missing number: right after it, "12+3=___", or right before it, "6*___=42".
    // So is one right before an operator, with an "=" further on: "___+5=12".
    bool isBlank(int line) const {
        for (int i = 0; i < int(t.size()); i++) {
            // A fraction's bar isn't a minus: otherwise the minus before 3/8 in 1 - 3/8 would be a blank before an operator.
            auto bar = bars.find(i);
            bool fraction = bar != bars.end() && bar->second == '/';
            bool sign = t[i].ch == '=', op = t[i].ch == '+' || t[i].ch == '*' || t[i].ch == '/' || (t[i].ch == '-' && t[i].w < H * 1.5 && !fraction);
            if ((!sign && !op) || i == line) continue;
            double after = t[line].x - t[i].x - t[i].w, before = t[i].x - t[line].x - t[line].w, dy = cy(line) - cy(i);
            if (dy < -H * .4 || dy > H * 1.1) continue;
            if (sign && ((after > -H * .3 && after < H * 1.5) || (before > -H * .3 && before < H * 1.2))) return true;
            if (op && before > -H * .3 && before < H * 1.2 && equalsAfter(i)) return true;
        }
        return false;
    }

    // Is there an "=" on the right of this symbol, in the same row?
    bool equalsAfter(int i) const {
        for (int j = 0; j < int(t.size()); j++) {
            double gap = t[j].x - t[i].x - t[i].w;
            if (t[j].ch == '=' && gap > 0 && gap < H * 8 && std::abs(cy(j) - cy(i)) < H * .5) return true;
        }
        return false;
    }

    // Numbers right above or below a fraction bar.
    std::vector<int> part(int bar, int way) const {
        std::vector<std::pair<double, int>> found;
        for (int i = 0; i < int(t.size()); i++) {
            if (!numberish(i, H) && !(numberish(i, H * .75) && isDigit(t[i].ch))) continue;  // smaller digits too, as in 2¾
            double gap = way < 0 ? t[bar].y - t[i].y - t[i].h : t[i].y - t[bar].y - t[bar].h;
            double pad = std::max(H * .15, t[bar].w * .2);
            // Measured by the digit too: on a page whose typical digits are small (say, a title), H alone is too strict.
            if ((cy(i) - cy(bar)) * way < 0 || gap < -H * .5 || gap > std::max(H, std::min(t[i].h, H * 1.5)) * .9) continue;
            if (cx(i) > t[bar].x - pad && cx(i) < t[bar].x + t[bar].w + pad) found.push_back({cx(i), i});
        }
        std::sort(found.begin(), found.end());
        std::vector<int> r;
        for (auto& f : found) r.push_back(f.second);
        return r;
    }

    // Is it level with an "=" or a "+" on either side?
    bool inRow(int bar) const {
        for (int i = 0; i < int(t.size()); i++) {
            if (t[i].ch != '=' && t[i].ch != '+') continue;
            double gap = t[i].x > t[bar].x ? t[i].x - t[bar].x - t[bar].w : t[bar].x - t[i].x - t[i].w;
            if (gap > -H * .3 && gap < H * (t[i].ch == '=' ? 5 : 1.5) && std::abs(cy(i) - cy(bar) - tilt * (cx(i) - cx(bar))) < H * .35) return true;
        }
        return false;
    }

    void horizontals() {
        std::vector<Item> items;
        calculationFractions(items);
        for (int i = 0; i < int(t.size()); i++) {
            if (used[i] || t[i].ch != '-' || t[i].w > H * 6 || t[i].w < H * .35) continue;
            auto n = part(i, -1), d = part(i, 1);
            // Not much wider than its numbers, whose digits may be bigger than the page's typical ones.
            double tall = H, span = 0;
            for (const auto* side : {&n, &d}) {
                if (side->empty()) continue;
                span = std::max(span, t[side->back()].x + t[side->back()].w - t[side->front()].x);
                for (int k : *side) tall = std::max(tall, t[k].h);
            }
            if (t[i].w > std::max(tall * 2.2, span + tall * 2.2)) continue;
            // 3/_ and _/3 look like a blank answer line or a minus, unless they're clearly in an exercise.
            if ((n.empty() && d.empty()) || ((n.empty() || d.empty()) && !inRow(i))) continue;
            auto orBlank = [&](const std::vector<int>& r) { return r.empty() ? std::string("_") : number(r); };
            Item f{'F', t[i].x, cy(i) - H / 2, t[i].w, H, n, orBlank(n) + "/" + orBlank(d), orBlank(n), orBlank(d)};
            f.tokens.push_back(i);
            bars[i] = '/';
            f.tokens.insert(f.tokens.end(), d.begin(), d.end());
            auto w = wholeNumber(i, n, d);
            if (!w.empty()) {
                f.whole = number(w);
                f.text = f.whole + " " + f.text;
                f.w = f.right() - t[w[0]].x, f.x = t[w[0]].x;
                f.tokens.insert(f.tokens.end(), w.begin(), w.end());
            }
            for (int k : f.tokens) used[k] = true;
            items.push_back(f);
        }
        boxOverBar(items);
        powers(items);
        for (int i = 0; i < int(t.size()); i++) {
            const Token& k = t[i];
            if (used[i] || k.ch == ',') continue;
            if (k.ch == '#' && k.h < H * .5) continue;  // a speck
            if (k.ch == '.' && flagOfDigit(i)) continue;
            char c = k.ch;
            if (c == '-' && isBlank(i) && k.w > H * .8) c = bars[i] = '_';
            else if (c == '-' && k.w > H * 1.4) continue;
            items.push_back({c, k.x, k.y, k.w, k.h, {i}, ""});
        }
        for (auto& chain : chains(items)) parse(chain);
    }

    // An exponent, the 3 of 2³: small digits right after a digit or a ")", their top level with its top or higher,
    // their bottom no lower than its middle. One item, '^', with the exponent as its text.
    void powers(std::vector<Item>& items) {
        auto isBase = [&](int i) { return isDigit(t[i].ch) || t[i].ch == ')'; };
        auto small = [&](int i, double h, double most = .75) { return !used[i] && isDigit(t[i].ch) && t[i].h < h * most && t[i].h > h * .3; };
        for (int b = 0; b < int(t.size()); b++) {
            if (!isBase(b) || (isDigit(t[b].ch) && t[b].h < H * .8)) continue;
            // A bracket is taller than a digit: measure against the digits. One as tall as the fractions in it has its
            // exponent up by its top: "(3/5)²".
            bool tall = t[b].ch == ')' && t[b].h > H * 1.6;
            double h = t[b].ch == ')' ? std::min(t[b].h, H) : t[b].h, top = tall ? t[b].y : t[b].ch == ')' ? t[b].y + (t[b].h - h) / 2 : t[b].y;
            double mid = top + h / 2;
            int first = -1;
            double least = h * .6;
            // By a tall bracket the exponent may be nearly digit-sized, and stick up past its top.
            for (int i = 0; i < int(t.size()); i++) {
                if (i == b || !small(i, h, tall ? .92 : .75)) continue;
                double gap = t[i].x - t[b].x - t[b].w;
                bool raised = t[i].y + t[i].h < mid + h * .12 && t[i].y < top + h * .2 && t[i].y > top - h * (tall ? 1 : .7);
                if (raised && gap > -h * .15 && gap < least) least = gap, first = i;
            }
            if (first < 0) continue;
            std::vector<int> e{first};
            for (bool more = true; more;) {  // more digits, as in 10¹²
                more = false;
                const Token& last = t[e.back()];
                for (int i = 0; i < int(t.size()); i++) {
                    if (std::find(e.begin(), e.end(), i) != e.end() || !small(i, h)) continue;
                    double gap = t[i].x - last.x - last.w;
                    if (gap > -last.h * .2 && gap < last.h * .5 && std::abs(cy(i) - cy(e.back())) < last.h * .3) {
                        e.push_back(i), more = true;
                        break;
                    }
                }
            }
            // Across, the exponent; up and down, its base's row too, so it chains with what follows: "2³ = 8".
            Box box = boxOf(e);
            double y0 = std::min(double(box.y), t[b].y), y1 = std::max(double(box.y + box.h), double(t[b].y + t[b].h));
            Item p{'^', double(box.x), y0, double(box.w), y1 - y0, e, number(e)};
            for (int i : e) used[i] = true;
            items.push_back(p);
        }
    }

    // A box for a missing numerator that touches its fraction bar comes as one symbol, a "?", with the denominator right
    // under it: □/6. It's a fraction when it's level with an operator or "=" next to it.
    void boxOverBar(std::vector<Item>& items) {
        for (int q = 0; q < int(t.size()); q++) {
            if (used[q] || t[q].ch != '?' || t[q].h > H * 3) continue;
            double bottom = t[q].y + t[q].h, pad = std::max(H * .15, t[q].w * .2);
            std::vector<std::pair<double, int>> found;
            for (int i = 0; i < int(t.size()); i++) {
                if (used[i] || !isDigit(t[i].ch) || cx(i) < t[q].x - pad || cx(i) > t[q].x + t[q].w + pad) continue;
                double gap = t[i].y - bottom;
                if (gap > -H * .3 && gap < H * .9) found.push_back({cx(i), i});
            }
            if (found.empty()) continue;
            bool level = false;
            for (int i = 0; i < int(t.size()) && !level; i++) {
                if (t[i].ch != '=' && t[i].ch != '+' && t[i].ch != '-' && t[i].ch != '*') continue;
                double gap = t[i].x > t[q].x ? t[i].x - t[q].x - t[q].w : t[q].x - t[i].x - t[i].w;
                level = i != q && gap > -H * .3 && gap < H * 1.5 && std::abs(cy(i) - bottom) < H * .5;
            }
            if (!level) continue;
            std::sort(found.begin(), found.end());
            std::vector<int> d;
            for (auto& f : found) d.push_back(f.second);
            Item f{'F', t[q].x, bottom - H / 2, t[q].w, H, {q}, "_/" + number(d), "_", number(d)};
            f.tokens.insert(f.tokens.end(), d.begin(), d.end());
            for (int k : f.tokens) used[k] = true;
            items.push_back(f);
        }
    }

    // A dot touching the top of a digit is part of it: the flag of a handwritten 1 that came apart, not a decimal point.
    bool flagOfDigit(int dot) const {
        const Token& k = t[dot];
        for (const Token& m : t) {
            if (!isDigit(m.ch) || k.y + k.h / 2 > m.y + m.h * .4 || k.y + k.h < m.y - m.h * .1) continue;
            double gap = m.x > k.x ? m.x - k.x - k.w : k.x - m.x - m.w;
            if (gap < m.h * .1) return true;
        }
        return false;
    }

    // The whole number of a mixed number, such as the 2 of 2¾: right before the bar, level with it, and taller than
    // the fraction's digits. Its tokens left to right, or nothing.
    std::vector<int> wholeNumber(int bar, const std::vector<int>& n, const std::vector<int>& d) const {
        std::vector<int> parts = n;
        parts.insert(parts.end(), d.begin(), d.end());
        if (parts.empty()) return {};
        double small = 0;
        for (int i : parts) small += t[i].h;
        small /= parts.size();
        auto mine = [&](int i) { return i == bar || std::find(parts.begin(), parts.end(), i) != parts.end(); };
        auto level = [&](int i, int with) { return std::abs(cy(i) - cy(with) - tilt * (cx(i) - cx(with))) < t[i].h * .35; };
        // Whatever is nearest on the left, in the bar's row.
        auto nearest = [&](double edge, int with) {
            int best = -1;
            double least = 1e9;
            for (int i = 0; i < int(t.size()); i++) {
                if (used[i] || mine(i) || t[i].ch == ',') continue;
                double gap = edge - t[i].x - t[i].w;
                if (gap < -small * .3 || gap > least || cx(i) >= edge) continue;
                if (std::abs(cy(i) - cy(with)) > small * 1.2) continue;
                least = gap, best = i;
            }
            return std::make_pair(best, least);
        };
        auto [first, gap] = nearest(t[bar].x, bar);
        if (first < 0 || !numberish(first, H * .6) || !level(first, bar)) return {};
        const Token& k = t[first];
        // Taller than the fraction's digits, as most fonts and hands write it. Some fonts make them about as tall: then
        // it must be right against the bar.
        bool taller = k.h >= small * 1.15, close = k.h >= small * .8 && gap < k.h * .6;
        if (gap > k.h || k.h > small * 3.2 || !(taller || close)) return {};
        std::vector<int> r{first};
        for (;;) {  // more digits, as in 12⅔
            auto [prev, g] = nearest(t[r.back()].x, r.back());
            if (prev < 0 || g > k.h * .5 || !numberish(prev, H * .6) || std::abs(t[prev].h - k.h) > k.h * .3 || !level(prev, r.back())) break;
            r.push_back(prev);
        }
        std::reverse(r.begin(), r.end());
        if (r.size() == 1 && digitOf(first) == '0') return {};  // no mixed number starts with 0: an empty circle
        return r;
    }

    // A fraction with a calculation on top or below, such as "(16+4)·18" over "6". Two plain numbers are left
    // to the usual fractions. Nothing may stick out past the bar, and both sides must be whole calculations.
    void calculationFractions(std::vector<Item>& items) {
        for (int b = 0; b < int(t.size()); b++) {
            if (used[b] || t[b].ch != '-' || t[b].w < H * .8 || std::abs(t[b].angle) > 10) continue;
            auto top = side(b, -1), bottom = side(b, 1);
            std::string n, d;
            if (top.empty() || bottom.empty() || !whole(top, n) || !whole(bottom, d)) continue;
            if (wrap(n) == n && wrap(d) == d) continue;
            Item f{'F', t[b].x, cy(b) - H / 2, t[b].w, H, {b}, wrap(n) + "/" + wrap(d), n, d, true, ""};
            for (auto* half : {&top, &bottom})
                for (const Item& m : *half) f.tokens.insert(f.tokens.end(), m.tokens.begin(), m.tokens.end());
            for (int k : f.tokens) used[k] = true;
            bars[b] = '/';
            items.push_back(f);
        }
    }

    // The symbols right above (-1) or below (+1) a bar, in a row, left to right. Empty if the row goes past the bar.
    std::vector<Item> side(int bar, int way) const {
        const Token& B = t[bar];
        double pad = H * .3;
        auto over = [&](int i) { return cx(i) > B.x - pad && cx(i) < B.x + B.w + pad; };
        auto skip = [&](int i) { return used[i] || i == bar || t[i].ch == ',' || (t[i].ch == '#' && t[i].h < H * .5); };
        int seed = -1;
        double best = H * .9;
        for (int i = 0; i < int(t.size()); i++) {
            if (skip(i) || !over(i)) continue;
            double gap = way < 0 ? B.y - t[i].y - t[i].h : t[i].y - B.y - B.h;
            if (gap > -H * .3 && gap < best) best = gap, seed = i;
        }
        std::vector<Item> row;
        if (seed < 0) return row;
        for (int i = 0; i < int(t.size()); i++) {
            if (skip(i) || std::abs(cy(i) - cy(seed)) > H * .6) continue;
            bool beside = t[i].x < B.x + B.w + H * .8 && t[i].x + t[i].w > B.x - H * .8;
            if (!over(i)) {
                if (beside) return {};  // part of something wider
                continue;
            }
            if (t[i].ch == '-' && t[i].w > H * 1.4) return {};  // a fraction in a fraction
            row.push_back({t[i].ch, t[i].x, t[i].y, t[i].w, t[i].h, {i}, ""});
        }
        std::sort(row.begin(), row.end(), [](const Item& a, const Item& b) { return a.x < b.x; });
        return row;
    }

    // Is this row one whole calculation? Its text, such as "(16+4)*18", in v.
    bool whole(std::vector<Item> s, std::string& v) const {
        for (size_t i = 0; i < s.size(); i++) {
            if (s[i].ch != '.') continue;
            // A dot: a decimal point, low between two digits, or a times at mid-height.
            if (i == 0 || i + 1 == s.size()) return false;
            bool low = s[i].cy() > s[i - 1].y + s[i - 1].h * .72;
            if (!low) s[i].ch = '*';
            else if (!isDigit(s[i - 1].ch) || !isDigit(s[i + 1].ch)) return false;
        }
        tidy(s);
        size_t k = 0;
        return expression(s, k, v) && k == s.size();
    }

    static bool isOperator(char c) { return c == '+' || c == '-' || c == '*' || c == '/'; }

    // Terms joined by + - * /, where a term is a number, a fraction, or a calculation in brackets.
    bool expression(const std::vector<Item>& s, size_t& k, std::string& v) const {
        std::string w;
        if (!term(s, k, v)) return false;
        while (k < s.size() && isOperator(s[k].ch)) {
            size_t j = k + 1;
            if (!term(s, j, w)) break;
            v += std::string(1, s[k].ch) + w;
            k = j;
        }
        return true;
    }

    bool term(const std::vector<Item>& s, size_t& k, std::string& v) const {
        if (k >= s.size()) return false;
        if (s[k].ch == '(') {
            size_t j = k + 1;
            if (!expression(s, j, v) || j >= s.size() || s[j].ch != ')') return false;
            v = "(" + v + ")", k = j + 1;
            exponent(s, k, v, s[j]);
            return true;
        }
        if (s[k].ch == 'F') return v = s[k++].text, true;
        if (!isDigit(s[k].ch)) return false;
        v.clear();
        const Item base = s[k];
        while (k < s.size() && (isDigit(s[k].ch) || s[k].ch == '.') && !raised(s[k], base)) v += s[k++].ch;
        exponent(s, k, v, base);
        return true;
    }

    // Small digits up by the top of a number or a bracket, as in a fraction's "9 ÷ 3²": its exponent.
    static bool raised(const Item& m, const Item& base) {
        double h = std::min(base.h, base.ch == ')' ? base.h * .75 : base.h), top = base.y + (base.h - h) / 2;
        return isDigit(m.ch) && m.h < h * .75 && m.h > h * .3 && m.y + m.h < top + h * .62 && m.y > top - h * .7;
    }
    static void exponent(const std::vector<Item>& s, size_t& k, std::string& v, const Item& base) {
        std::string e;
        while (k < s.size() && raised(s[k], base)) e += s[k++].ch;
        if (!e.empty()) v += "^" + e;
    }

    // A bracket with no partner, right against a digit, is a 1: "(2+3)" needs both. So is a '/' without a number
    // (or a missing number) on each side.
    void tidy(std::vector<Item>& s) const {
        auto isNum = [&](size_t i) { return i < s.size() && (isDigit(s[i].ch) || s[i].ch == 'F'); };
        std::vector<size_t> open;
        std::vector<bool> paired(s.size(), false);
        for (size_t i = 0; i < s.size(); i++) {
            if (s[i].ch == '(') open.push_back(i);
            else if (s[i].ch == ')' && !open.empty()) paired[i] = paired[open.back()] = true, open.pop_back();
        }
        for (size_t i = 0; i < s.size(); i++) {
            if ((s[i].ch != '(' && s[i].ch != ')') || paired[i]) continue;
            bool touching = (i > 0 && isDigit(s[i - 1].ch) && s[i].x - s[i - 1].right() < H * .5) ||
                            (isNum(i + 1) && s[i + 1].ch != 'F' && s[i + 1].x - s[i].right() < H * .5);
            if (touching) s[i].ch = '1';
        }
        auto isTerm = [&](size_t i, char bracket) { return isNum(i) || (i < s.size() && (s[i].ch == '?' || s[i].ch == '_' || s[i].ch == bracket)); };
        for (size_t i = 0; i < s.size(); i++)
            if (s[i].ch == '/' && !t[s[i].tokens[0]].sure && !((i > 0 && isTerm(i - 1, ')')) && isTerm(i + 1, '('))) s[i].ch = '1';
    }

    // Is b next to a, on its right? Returns the gap, or -1e9.
    double follows(const Item& a, const Item& b) const {
        double gap = b.x - a.right();
        auto num = [](char c) { return isDigit(c) || c == '#'; };
        const double H = std::max(this->H, std::min(a.h, b.h));
        // A comparison sign, or the empty circle for one: a round 0 with room around it.
        auto sign = [](const Item& m) { return m.ch == '<' || m.ch == '>' || (m.ch == '0' && m.w > m.h * .85); };
        double reach = (a.ch == '=' && b.ch == 'F') || (a.ch == 'F' && b.ch == '=') ? 5 : a.ch == '=' || b.ch == '=' || sign(a) || sign(b) ? 2.2 : num(a.ch) && num(b.ch) ? .8 : 1.5;
        if (b.cx() <= a.cx() || gap < -H * .5 || gap > H * reach) return -1e9;
        double dy = std::abs(b.cy() - a.cy() - tilt * (b.cx() - a.cx()));
        double tol = a.ch == '_' || b.ch == '_' ? 1 : a.ch == '.' || b.ch == '.' ? .8 : .55;
        return dy < H * tol ? gap : -1e9;
    }

    std::vector<std::vector<Item>> chains(const std::vector<Item>& items) const {
        int n = int(items.size());
        std::vector<int> next(n, -1), prev(n, -1);
        auto nearest = [&](int i, bool toRight) {
            int best = -1;
            double least = 1e9;
            for (int j = 0; j < n; j++) {
                if (j == i) continue;
                double gap = toRight ? follows(items[i], items[j]) : follows(items[j], items[i]);
                if (gap > -1e8 && gap < least) least = gap, best = j;
            }
            return best;
        };
        for (int i = 0; i < n; i++) {
            int j = nearest(i, true);
            if (j >= 0 && nearest(j, false) == i) next[i] = j, prev[j] = i;
        }
        std::vector<std::vector<Item>> all;
        for (int i = 0; i < n; i++) {
            if (prev[i] >= 0) continue;
            std::vector<Item> chain;
            for (int j = i; j >= 0; j = next[j]) chain.push_back(items[j]);
            all.push_back(chain);
        }
        return all;
    }

    // Cut a chain at labels such as "3." and ".3", then read exercises from what's left.
    void parse(const std::vector<Item>& chain) {
        std::vector<std::vector<Item>> parts(1);
        for (size_t i = 0; i < chain.size(); i++) {
            Item k = chain[i];
            const Item* before = i > 0 ? &chain[i - 1] : nullptr;
            const Item* after = i + 1 < chain.size() ? &chain[i + 1] : nullptr;
            if (k.ch == '.' && before && after) {
                // A decimal point: low, and tight between two digits.
                auto digit = [&](const Item& m) { return isDigit(m.ch) || (m.ch == '/' && !t[m.tokens[0]].sure); };
                double h = (before->h + after->h) / 2, base = (before->y + before->h + after->y + after->h) / 2;
                bool point = digit(*before) && digit(*after) && k.x - before->right() < h * .4 && after->x - k.right() < h * .4 && k.cy() > base - h * .28;
                size_t digits = 0;
                while (i + 1 + digits < chain.size() && isDigit(chain[i + 1 + digits].ch)) digits++;
                if (point && digits == 3 && tall(k.w, k.h)) continue;  // a comma
                if (point) {
                    parts.back().push_back(k);
                    continue;
                }
                bool low = k.cy() > before->cy() + std::max(before->h, H * .6) * .24;
                // A dot closer to the digits after it than to what's before it is a label's: "23+4  .3".
                double gapBefore = k.x - before->right(), gapAfter = after->x - k.right();
                bool label = gapBefore > H * .45 && gapAfter < gapBefore * .5;
                if (!low && !label) k.ch = '*';
            }
            // Where a blank goes, something the CNN couldn't name is a blank: an unusual "?", or an answer crossed out.
            // That's next to "=" or an operator, with no number on either side, and as tall as a digit.
            auto sign = [](const Item* m) { return m && (m->ch == '=' || isOperator(m->ch)); };
            if (k.ch == '#' && k.h > H * .8 && (!before || sign(before)) && (!after || sign(after)) && (sign(before) || sign(after))) k.ch = '?';
            if (k.ch != '.' && k.ch != '#') {
                parts.back().push_back(k);
                continue;
            }
            // The digits next to the cut are a label: "3." on its left or ".3" on its right, whichever is closer.
            double toLeft = before && isDigit(before->ch) ? k.x - before->right() : 1e9;
            double toRight = after && isDigit(after->ch) ? after->x - k.right() : 1e9;
            std::vector<Item>& left = parts.back();
            if (k.ch == '#' || toLeft <= toRight) {
                double x = k.x;
                while (after && !left.empty() && isDigit(left.back().ch) && x - left.back().right() < H * .5) x = left.back().x, left.pop_back();
            } else {
                for (double x = k.right(); i + 1 < chain.size() && isDigit(chain[i + 1].ch) && chain[i + 1].x - x < H * .5; i++) x = chain[i + 1].right();
            }
            parts.emplace_back();
        }
        for (auto& p : parts) read(p);
    }

    // Room on both sides, as around a sign: not a digit or a mark crowded into a number.
    static bool roomy(const std::vector<Item>& s, size_t k) {
        double room = s[k].w * .3;
        return k > 0 && k + 1 < s.size() && s[k].x - s[k - 1].right() > room && s[k + 1].x - s[k].right() > room;
    }

    bool isApprox(const std::vector<Item>& s, size_t k) const { return k < s.size() && s[k].ch == '=' && approx[s[k].tokens[0]]; }

    // The empty circle of a comparison is often read as a 0. A round 0, alone, between two things it could compare,
    // becomes 'O'.
    void circles(std::vector<Item>& s) const {
        auto side = [&](size_t k, bool left) {
            char c = s[k].ch;
            return isDigit(c) || c == 'F' || c == (left ? ')' : '(') || (left && c == '.');
        };
        for (size_t k = 1; k + 1 < s.size(); k++) {
            const Item& m = s[k];
            if (m.ch != '0' || m.w < m.h * .85 || !side(k - 1, true) || !side(k + 1, false)) continue;
            if (m.tokens.size() != 1 || t[m.tokens[0]].confidence < .8) continue;  // a sure, round 0: a scribble isn't
            if (roomy(s, k)) s[k].ch = 'O';
        }
    }

    // A minus that is a number's sign, as in "-6 - 5" or "3 - -14", becomes 'm'. It comes first, or after an
    // operator, "(" or "=", and it's short and right against the number or bracket after it.
    void signs(std::vector<Item>& s) const {
        for (size_t k = 0; k + 1 < s.size(); k++) {
            const Item &m = s[k], &next = s[k + 1];
            if (m.ch != '-' || m.w > H * 1.2) continue;
            char before = k > 0 ? s[k - 1].ch : 0;
            bool after = k == 0 || isOperator(before) || before == '(' || before == '=' || before == '<' || before == '>';
            bool number = isDigit(next.ch) || next.ch == '(' || next.ch == 'F';
            if (after && number && next.x - m.right() < H * .6) s[k].ch = 'm';
        }
    }

    void read(std::vector<Item>& s) {
        auto isNum = [&](size_t i) { return i < s.size() && (isDigit(s[i].ch) || s[i].ch == 'F'); };
        tidy(s);
        auto isOp = [&](size_t i) { return i < s.size() && (s[i].ch == '+' || s[i].ch == '-' || s[i].ch == '*' || s[i].ch == '/'); };
        auto inNumber = [&](size_t i) { return i < s.size() && (isDigit(s[i].ch) || s[i].ch == '.'); };
        auto num = [&](size_t& i, std::string& text) {
            if (!isNum(i)) return false;
            text.clear();
            if (s[i].ch == 'F') return text = s[i++].text, true;
            while (inNumber(i)) text += s[i++].ch;
            return true;
        };
        circles(s);
        signs(s);
        for (size_t start = 0; start < s.size();) {
            size_t i = start, end;
            Exercise x;
            x.layout = "horizontal";
            std::string text;
            auto is = [&](size_t k, char c) { return k < s.size() && s[k].ch == c; };
            auto isBlank = [&](size_t k) { return is(k, '?') || is(k, '_'); };
            // "? = 2/4", or rounding: "___ ≈ 0.43"
            if (isBlank(start) && is(start + 1, '=') && (is(start + 2, 'F') || (isApprox(s, start + 1) && isNum(start + 2)))) {
                size_t j = start + 2;
                if (num(j, text) && !isOp(j) && !is(j, '=')) {
                    x.operands = {text};
                    add(x, s, start, j);
                    start = j;
                    continue;
                }
            }
            // An exponent after a number or a bracket: "15^2".
            auto power = [&](size_t& k, std::string& v) {
                if (is(k, '^')) v += "^" + s[k++].text;
            };
            // A missing number: a "?" or a line next to an operator, as in "6*?=42" or "?+5=12".
            // Or a whole calculation in brackets: "(4+9)", which is one operand.
            std::function<bool(size_t&, std::string&)> operand = [&](size_t& k, std::string& v) {
                if (is(k, 'm')) {  // a negative number, or a minus before a bracket: "-6", "-(4+9)"
                    size_t j = k + 1;
                    if (!operand(j, v) || v == "_") return false;
                    v = "-" + v, k = j;
                    return true;
                }
                if (is(k, '(')) {
                    size_t j = k + 1;
                    std::string inner, w;
                    if (!operand(j, inner)) return false;
                    while (isOp(j)) {
                        size_t m = j + 1;
                        if (!operand(m, w)) return false;
                        inner += std::string(1, s[j].ch) + w;
                        j = m;
                    }
                    if (!is(j, ')')) return false;
                    v = "(" + inner + ")", k = j + 1;
                    power(k, v);
                    return true;
                }
                if (isBlank(k) && (isOp(k + 1) || (k > 0 && isOp(k - 1)))) return v = "_", k++, true;
                return num(k, v) && (power(k, v), true);
            };
            if (!operand(i, text)) { start++; continue; }
            x.operands.push_back(text);
            while (isOp(i)) {
                size_t j = i + 1;
                if (!operand(j, text)) break;
                x.operators.push_back(std::string(1, s[i].ch));
                x.operands.push_back(text);
                i = j;
            }
            // A comparison: "3/4 ○ 2/3", "0.45 < 0.5", "4·6 □ 25". Between the two sides, a sign or a gap for one.
            if (is(i, '<') || is(i, '>') || is(i, 'O') || (isBlank(i) && roomy(s, i) && s[i].w > H * .5)) {
                size_t j = i + 1;
                Exercise y = x;
                bool right = operand(j, text) && text != "_";
                if (right) y.operands.push_back(text);
                while (right && isOp(j)) {
                    size_t m = j + 1;
                    if (!operand(m, text)) break;
                    y.operators.push_back(std::string(1, s[j].ch));
                    y.operands.push_back(text);
                    j = m;
                }
                bool sides = right && std::none_of(y.operands.begin(), y.operands.end(), [](const std::string& o) { return o == "_"; });
                if (sides && !is(j, '=') && !(start > 0 && is(start - 1, '='))) {
                    if (!is(i, '<') && !is(i, '>')) s[i].ch = 'O';
                    y.operators.insert(y.operators.begin() + x.operators.size(), std::string(1, s[i].ch == 'O' ? '?' : s[i].ch));
                    add(y, s, start, j);
                    start = j;
                    continue;
                }
            }
            if (x.operators.empty() && is(start, 'F') && s[start].calculation && !is(i, '=') && !(start > 0 && is(start - 1, '='))) {
                // A calculation as a fraction, on its own: "(16+4)·18" over "6".
                add(x, s, start, start + 1);
                start++;
                continue;
            }
            // A power on its own is a calculation too, with an "=": "2^3 = 8".
            bool lonePower = x.operators.empty() && x.operands[0].find('^') != std::string::npos && is(i, '=');
            // So is a minus before a bracket: "-(4^2-3^2)".
            bool negated = x.operators.empty() && x.operands[0].rfind("-(", 0) == 0;
            if (x.operators.empty() && !lonePower && !negated) {
                // Nothing to calculate, but equal fractions: "15/45 = 3/9". Or rounding: "0.1 ≈ 0.12".
                size_t j = i + 1, after = j;
                bool fraction = is(start, 'F') || is(j, 'F') || isApprox(s, i), whole = false;
                if (is(i, '=') && fraction) {
                    if (num(after, text)) {
                        whole = !isOp(after);
                        x.answer = text;
                        while (whole && is(after, '=')) {
                            size_t k = after + 1;
                            if (!num(k, text) || isOp(k)) break;
                            x.answer += "=" + text, after = k;
                        }
                    } else {
                        whole = !is(j + 1, '=');
                        if (isBlank(j)) after = j + 1;
                    }
                }
                // A rounding is close to the number it rounds: "0.1 ≈ 0.12", "48 ≈ 50", but not "9 ≈ 0".
                if (whole && isApprox(s, i) && !is(start, 'F') && !is(j, 'F') && !x.operands.empty() && !x.answer.empty()) {
                    double a = std::atof(x.operands[0].c_str()), b = std::atof(x.answer.c_str());
                    whole = std::abs(a - b) <= std::max(std::abs(a), std::abs(b)) * .5;
                }
                if (whole) add(x, s, start, after);
                start = whole ? after : i;
                continue;
            }
            size_t first = start;
            end = i;
            bool equals = i < s.size() && s[i].ch == '=';
            if (equals) {
                end = ++i;
                // Each side after an "=" can be a calculation, and more "=" can follow: "7*(10+3)=7*10+7*3=91",
                // "6*14=6*10+6*?=?". The answer is the last side.
                for (;;) {
                    size_t j = i;
                    std::string side, w;
                    if (!operand(j, side)) {
                        x.answer.clear();  // nothing after this "=", or a blank
                        if (isBlank(i) && !is(i + 1, '=') && !isOp(i + 1)) end = i + 1;
                        break;
                    }
                    while (isOp(j)) {
                        size_t m = j + 1;
                        if (!operand(m, w)) break;
                        side += std::string(1, s[j].ch) + w;
                        j = m;
                    }
                    x.answer = side, end = j;
                    if (!is(j, '=')) break;
                    i = end = j + 1;
                }
                // A division's remainder, in brackets after its answer: "47:5 = 9 (2)", or blank, "47:5 = __ (__)".
                bool division = std::find(x.operators.begin(), x.operators.end(), "/") != x.operators.end();
                size_t k = end + 1;
                std::string rest;
                bool number = num(k, rest);
                if (!number && isBlank(k)) rest = "_", k++;
                bool plain = x.answer.find_first_of("+-*/(^=") == std::string::npos;
                if (division && plain && is(end, '(') && !rest.empty() && rest.find('/') == std::string::npos && is(k, ')')) {
                    x.remainder = rest == "_" ? "" : rest;
                    s[end].ch = 'r', s[k].ch = 'R';
                    end = k + 1;
                }
            } else if (start > 0 && s[start - 1].ch == '=') {
                // Answer on the left: "? = 23*4".
                equals = true;
                first = start - 1;
                if (first > 0 && (s[first - 1].ch == '?' || s[first - 1].ch == '_')) first--;
                else if (first > 0 && s[first - 1].ch == 'F') x.answer = s[--first].text;
                else while (first > 0 && inNumber(first - 1)) x.answer.insert(0, 1, s[--first].ch);
            }
            // With no "=", only a clear operator will do: "-" and "/" are too easily a stray mark.
            // A missing number needs the "=", and something that isn't missing.
            auto missing = [](const std::string& o) { return o == "_"; };
            size_t blanks = std::count_if(x.operands.begin(), x.operands.end(), missing);
            if (blanks == x.operands.size()) { start = std::max(end, start + 1); continue; }
            bool clear = !blanks && !negated && std::all_of(x.operators.begin(), x.operators.end(), [](const std::string& o) { return o == "+" || o == "*"; });
            for (size_t k = first; k < end; k++)
                for (int id : s[k].tokens) clear = clear && confidenceOf(id) >= .5;
            if (equals || clear) add(x, s, first, end);
            else if (!blanks) x.guessed = true, add(x, s, first, end);
            start = std::max(end, start + 1);
        }
    }

    // Items first to end - 1 are an exercise.
    void add(Exercise& x, const std::vector<Item>& s, size_t first, size_t end) {
        x.layout = "horizontal";
        std::vector<int> all;
        for (size_t k = first; k < end; k++) {
            const Item& m = s[k];
            all.insert(all.end(), m.tokens.begin(), m.tokens.end());
            if (isDigit(m.ch)) {
                std::vector<int> digits = m.tokens;
                std::string value(1, m.ch);
                for (; k + 1 < end && (isDigit(s[k + 1].ch) || s[k + 1].ch == '.'); k++) {
                    value += s[k + 1].ch;
                    digits.push_back(s[k + 1].tokens[0]);
                    all.push_back(s[k + 1].tokens[0]);
                }
                x.parts.push_back({Part::Number, value, "", "", boxOf(digits)});
            } else if (m.ch == 'F') {
                auto known = [](const std::string& v) { return v == "_" ? std::string() : v; };
                x.parts.push_back({Part::Fraction, m.whole, known(m.top), known(m.bottom), boxOf(m.tokens)});
            } else if (m.ch == '=') {
                x.parts.push_back({Part::Equals, approx[m.tokens[0]] ? "~" : "", "", "", boxOf(m.tokens)});
            } else if (m.ch == '?' || m.ch == '_') {
                x.parts.push_back({Part::Blank, "", "", "", boxOf(m.tokens)});
            } else if (m.ch == 'O' || m.ch == '<' || m.ch == '>') {
                x.parts.push_back({Part::Compare, m.ch == 'O' ? "" : std::string(1, m.ch), "", "", boxOf(m.tokens)});
            } else if (m.ch == 'r') {  // a remainder, up to its 'R': "(2)"
                std::vector<int> mine = m.tokens;
                std::string value;
                for (k++; k < end; k++) {
                    all.insert(all.end(), s[k].tokens.begin(), s[k].tokens.end());
                    mine.insert(mine.end(), s[k].tokens.begin(), s[k].tokens.end());
                    if (s[k].ch == 'R') break;
                    if (isDigit(s[k].ch) || s[k].ch == '.') value += s[k].ch;
                }
                x.parts.push_back({Part::Remainder, value, "", "", boxOf(mine)});
            } else if (m.ch == '^') {
                x.parts.push_back({Part::Power, m.text, "", "", boxOf(m.tokens)});
            } else if (m.ch == '(' || m.ch == ')') {
                x.parts.push_back({Part::Bracket, std::string(1, m.ch), "", "", boxOf(m.tokens)});
            } else {
                x.parts.push_back({Part::Operator, m.ch == 'm' ? "-" : std::string(1, m.ch), "", "", boxOf(m.tokens)});
            }
        }
        for (int id : all) used[id] = true;
        finish(x, all);
    }
};

}  // namespace

std::vector<Exercise> group(const std::vector<Token>& tokens) { return Grouper(tokens).run(); }

}  // namespace mathocr
