#include "editor.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace mathocr {

namespace {

// In LaTeX, on the screen. ○ is the gap for a < or >, drawn as a circle.
const std::pair<const char*, const char*> kSigns[] = {{"\\times", "×"}, {"\\div", "÷"}, {"-", "−"}, {"\\approx", "≈"}, {"\\bigcirc", "○"}};
const char* kKeys[] = {"0", "1", "2", "3", "4", "5", "6", "7", "8", "9", ".", "+", "−", "×", "÷", "=", "≈", "<", ">", "(", ")", "blank", "fraction", "delete", "left", "right"};
const double kLine = 1.3;  // line height

bool isNumber(char c) { return (c >= '0' && c <= '9') || c == '.'; }
bool isNumber(const Item& i) { return i.type == Item::Sign && isNumber(i.text[0]); }
bool isBracket(const Item& i) { return i.type == Item::Sign && (i.text == "(" || i.text == ")"); }
bool isCircle(const Item& i) { return i.type == Item::Sign && i.text == "○"; }
// A mixed number, 2¾: a fraction right after a number, with nothing between.
bool isMixed(const std::vector<Item>& items, size_t i) { return i > 0 && items[i].type == Item::Fraction && isNumber(items[i - 1]); }

std::vector<std::string> tokens(const std::string& s) {
    std::vector<std::string> out;
    for (size_t i = 0; i < s.size();) {
        size_t start = i++;
        if (s[start] == ' ') continue;
        if (s[start] == '\\') {
            if (i < s.size() && s[i] == '\\') i++;
            else while (i < s.size() && s[i] >= 'a' && s[i] <= 'z') i++;
            std::string name = s.substr(start, i - start);
            if (name == "\\begin" || name == "\\end") {  // with its {array}{r}
                while (i < s.size() && s[i] == '{') {
                    size_t close = s.find('}', i);
                    i = close == std::string::npos ? s.size() : close + 1;
                }
            }
        } else if (s[start] != '{' && s[start] != '}') {
            while (i < s.size() && !strchr(" \\{}", s[i])) i++;
        }
        out.push_back(s.substr(start, i - start));
    }
    return out;
}

struct Parser {
    std::vector<std::string> t;
    size_t at = 0;

    void symbol(std::vector<Item>& into) {
        std::string token = t[at++];
        if (token == "\\square") into.push_back({Item::Blank, "", {}, {}});
        else if (token == "\\frac") {
            Item f{Item::Fraction, "", {}, {}};
            f.top = part();
            f.bottom = part();
            into.push_back(f);
        } else {
            for (auto& s : kSigns)
                if (token == s.first) return into.push_back({Item::Sign, s.second, {}, {}});
            if (token[0] == '{' || token[0] == '}' || token[0] == '\\') return;
            for (char c : token) into.push_back({Item::Sign, std::string(1, c), {}, {}});
        }
    }

    std::vector<Item> part() {
        std::vector<Item> out;
        if (at < t.size() && t[at] == "{") at++;
        while (at < t.size() && t[at] != "}") symbol(out);
        at++;
        if (out.size() == 1 && out[0].type == Item::Blank) out.clear();
        return out;
    }
};

std::string line(const std::vector<Item>& items) {
    std::string out;
    for (size_t i = 0; i < items.size(); i++) {
        const Item& m = items[i];
        if (i > 0 && !(isNumber(m) && isNumber(items[i - 1])) && !isMixed(items, i)) out += ' ';
        if (m.type == Item::Blank) out += "\\square";
        else if (m.type == Item::Fraction) out += "\\frac{" + (m.top.empty() ? "\\square" : line(m.top)) + "}{" + (m.bottom.empty() ? "\\square" : line(m.bottom)) + "}";
        else {
            std::string word = m.text;
            for (auto& s : kSigns)
                if (word == s.second) word = s.first;
            out += word;
        }
    }
    return out;
}

double width(const std::vector<Item>& items) {
    double w = .2;
    for (const Item& i : items) w += i.type == Item::Blank || isCircle(i) ? 1 : i.type == Item::Fraction ? std::max({.8, width(i.top), width(i.bottom)}) + .6 : isNumber(i) ? .62 : isBracket(i) ? .5 : 1.2;
    return w;
}

std::string speak(const std::vector<Item>& items) {
    std::string out;
    for (size_t i = 0; i < items.size(); i++) {
        const Item& m = items[i];
        if (isMixed(items, i)) out += " and ";
        else if (i > 0 && !(isNumber(m) && isNumber(items[i - 1]))) out += ' ';
        auto part = [](const std::vector<Item>& p) { return p.empty() ? std::string("_") : speak(p); };
        out += m.type == Item::Blank || isCircle(m) ? "_" : m.type == Item::Fraction ? part(m.top) + "/" + part(m.bottom) : m.text;
    }
    return out;
}

std::string quoted(const std::string& s) {
    std::string out = "\"";
    for (char c : s) out += c == '\\' || c == '"' ? std::string("\\") + c : std::string(1, c);
    return out + "\"";
}

std::string json(const std::vector<Item>& items) {
    std::string out = "[";
    for (const Item& i : items) {
        if (out.size() > 1) out += ", ";
        out += i.type == Item::Fraction ? "{\"top\": " + json(i.top) + ", \"bottom\": " + json(i.bottom) + "}" : quoted(i.text);
    }
    return out + "]";
}

// Without the closing brace.
std::string describe(const Sum& sum) {
    double w = 1, h = 0;
    std::string rows, spoken;
    if (!sum.division.empty()) {
        const std::vector<Item>&answer = sum.rows[0].items, &divisor = sum.rows[1].items, &dividend = sum.rows[2].items;
        w = std::max({w, width(answer), width(divisor) + width(dividend) + .6});
        h = 2 * kLine + .3;
        auto say = [](const std::vector<Item>& p) { return p.empty() ? std::string("_") : speak(p); };
        spoken = say(dividend) + " ÷ " + say(divisor) + " = " + say(answer);
        rows = json(answer) + ", " + json(divisor) + ", " + json(dividend);
    }
    for (const Row& r : sum.division.empty() ? sum.rows : std::vector<Row>{}) {
        bool fraction = std::any_of(r.items.begin(), r.items.end(), [](const Item& i) { return i.type == Item::Fraction; });
        w = std::max(w, width(r.items));
        h += r.line ? .2 : fraction ? 2 * kLine + .3 : kLine;
        rows += (rows.empty() ? "" : ", ") + (r.line ? "null" : json(r.items));
        std::string say = r.line ? "=" : speak(r.items);
        if (!say.empty()) spoken += (spoken.empty() ? "" : " ") + say;
    }
    char size[64];
    snprintf(size, sizeof size, "\"width\": %d.%02d, \"height\": %d.%02d", int(w), int(w * 100) % 100, int(h), int(h * 100) % 100);  // not %f: it depends on the phone's language
    return std::string("{\"vertical\": ") + (sum.vertical ? "true" : "false") + ", \"division\": " + quoted(sum.division) + ", " + size + ", \"spoken\": " + quoted(spoken) +
           ", \"rows\": [" + rows + "]";
}

// \begin{array}{r} 21 \\ 4 \enclose{longdiv}{84} \end{array}, with left,top for 4|84, or
// \begin{array}{rl} 21 & \\ \enclose{top,right}{84} & 4 \end{array}. See divisionLatex() in to_json/group.cpp.
Sum parseDivision(Parser& p) {
    Sum sum;
    sum.rows.assign(3, Row{false, {}});
    std::vector<Item> before, after, *into = &before;
    while (p.at < p.t.size()) {
        const std::string& token = p.t[p.at];
        if (token.compare(0, 4, "\\end") == 0) break;
        if (token.compare(0, 6, "\\begin") == 0 || token == "&") {
            p.at++;
        } else if (token == "\\\\") {  // after the answer
            sum.rows[0].items = before;
            before.clear(), p.at++;
        } else if (token == "\\enclose") {
            p.at++;
            std::string notation;
            if (p.at < p.t.size() && p.t[p.at] == "{") p.at++;
            for (; p.at < p.t.size() && p.t[p.at] != "}"; p.at++) notation += p.t[p.at];
            p.at++;
            sum.division = notation == "longdiv" ? "longdiv" : notation == "top,right" ? "right" : "left";
            sum.rows[2].items = p.part();
            into = &after;
        } else {
            p.symbol(*into);
        }
    }
    sum.rows[1].items = sum.division == "right" ? after : before;
    return sum;
}

}  // namespace

Sum parseLatex(const std::string& latex) {
    Sum sum;
    std::vector<Row> rows(1, Row{false, {}});
    Parser p{tokens(latex)};
    if (std::find(p.t.begin(), p.t.end(), "\\enclose") != p.t.end()) return parseDivision(p);
    while (p.at < p.t.size()) {
        const std::string& token = p.t[p.at];
        if (token.compare(0, 6, "\\begin") == 0) sum.vertical = true, p.at++;
        else if (token.compare(0, 4, "\\end") == 0) break;
        else if (token == "\\\\") rows.push_back({false, {}}), p.at++;
        else if (token == "\\hline") rows.insert(rows.end() - 1, Row{true, {}}), p.at++;
        else p.symbol(rows.back().items);
    }
    for (Row& r : rows)
        if (r.line || !r.items.empty()) sum.rows.push_back(r);
    return sum;
}

std::string toLatex(const Sum& sum) {
    if (std::all_of(sum.rows.begin(), sum.rows.end(), [](const Row& r) { return r.items.empty(); })) return "";
    if (!sum.division.empty()) {
        std::string answer = line(sum.rows[0].items), divisor = line(sum.rows[1].items), dividend = line(sum.rows[2].items);
        if (sum.division == "right")
            return "\\begin{array}{rl}" + (answer.empty() ? "" : " " + answer + " & \\\\") + " \\enclose{top,right}{" + dividend + "} &" + (divisor.empty() ? "" : " " + divisor) + " \\end{array}";
        return "\\begin{array}{r}" + (answer.empty() ? "" : " " + answer + " \\\\") + (divisor.empty() ? "" : " " + divisor) + " \\enclose{" + (sum.division == "longdiv" ? "longdiv" : "left,top") + "}{" + dividend + "} \\end{array}";
    }
    std::string out = sum.vertical ? "\\begin{array}{r}" : "";
    bool afterNumber = false;
    for (const Row& r : sum.rows) {
        if (!r.line && r.items.empty()) continue;
        if (!sum.vertical) out += (out.empty() ? "" : " ") + line(r.items);
        else out += r.line ? " \\\\ \\hline" : (afterNumber ? " \\\\ " : " ") + line(r.items);
        afterNumber = !r.line;
    }
    return out + (sum.vertical ? " \\end{array}" : "");
}

std::string drawing(const std::string& latex) { return describe(parseLatex(latex)) + "}"; }

Editor::Editor(const std::string& latex) : sum(parseLatex(latex)) {
    if (!sum.division.empty()) {  // at the end of the answer
        caret.row = 0, caret.index = int(sum.rows[0].items.size());
        return;
    }
    if (sum.rows.empty() || sum.rows.back().line) sum.rows.push_back({false, {}});  // room for an answer
    caret.row = int(sum.rows.size()) - 1;
    caret.index = int(sum.rows.back().items.size());
}

bool Editor::valid(const Caret& c) const {
    if (c.row < 0 || c.row >= int(sum.rows.size()) || sum.rows[c.row].line) return false;
    const std::vector<Item>* items = &sum.rows[c.row].items;
    if (c.fraction >= 0) {
        if (c.fraction >= int(items->size()) || (*items)[c.fraction].type != Item::Fraction) return false;
        items = c.bottom ? &(*items)[c.fraction].bottom : &(*items)[c.fraction].top;
    }
    return c.index >= (c.selected ? 1 : 0) && c.index <= int(items->size());
}

void Editor::place(const Caret& c) {
    if (valid(c)) caret = c;
}

std::vector<Item>& Editor::field() {
    std::vector<Item>& row = sum.rows[caret.row].items;
    return caret.fraction < 0 ? row : caret.bottom ? row[caret.fraction].bottom : row[caret.fraction].top;
}

// Fractions hold only numbers (no signs or brackets), and a vertical exercise has no fractions, "=", "≈", "<" or ">".
// A long division holds only numbers.
bool Editor::canPress(const std::string& key) const {
    if (std::find(std::begin(kKeys), std::end(kKeys), key) == std::end(kKeys)) return false;
    if (!sum.division.empty()) return isNumber(key[0]) || key == "delete" || key == "left" || key == "right";
    bool inFraction = caret.fraction >= 0;
    if (key == "fraction" || key == "=" || key == "≈" || key == "<" || key == ">") return !sum.vertical && !inFraction;
    return !(inFraction && (key == "+" || key == "−" || key == "×" || key == "÷" || key == "(" || key == ")"));
}

void Editor::press(const std::string& key) {
    if (!canPress(key)) return;
    std::vector<Item>& items = field();

    if (key == "left" || key == "right") {
        // Every place there is, in order.
        // In the order they're seen: a long division's answer, then its divisor and dividend from left to right.
        std::vector<int> rows;
        for (int row = 0; row < int(sum.rows.size()); row++) rows.push_back(row);
        if (sum.division == "right") rows = {0, 2, 1};
        std::vector<Caret> all;
        for (int row : rows) {
            if (sum.rows[row].line) continue;
            const std::vector<Item>& r = sum.rows[row].items;
            for (int i = 0; i <= int(r.size()); i++) {
                all.push_back({row, -1, false, i, false});
                if (i == int(r.size()) || r[i].type != Item::Fraction) continue;
                for (bool bottom : {false, true})
                    for (int k = 0; k <= int((bottom ? r[i].bottom : r[i].top).size()); k++) all.push_back({row, i, bottom, k, false});
            }
        }
        for (size_t i = 0; i < all.size(); i++) {
            const Caret& c = all[i];
            if (c.row != caret.row || c.fraction != caret.fraction || c.bottom != caret.bottom || c.index != caret.index) continue;
            size_t to = key == "right" ? i + 1 : i - 1;
            caret = to < all.size() ? all[to] : c;
            return;
        }
        return;
    }

    if (key == "delete") {
        if (caret.index > 0) {
            // A fraction takes two presses: the first selects it.
            if (items[caret.index - 1].type == Item::Fraction && !caret.selected) {
                caret.selected = true;
                return;
            }
            items.erase(items.begin() + --caret.index);
        } else if (caret.fraction >= 0) {
            std::vector<Item>& row = sum.rows[caret.row].items;
            const Item& f = row[caret.fraction];
            if (caret.bottom) {
                caret.bottom = false, caret.index = int(f.top.size());
            } else {
                int at = caret.fraction;
                if (f.top.empty() && f.bottom.empty()) row.erase(row.begin() + at);
                caret = {caret.row, -1, false, at, false};
            }
        }
        caret.selected = false;
        return;
    }

    Item item{key == "fraction" ? Item::Fraction : key == "blank" ? Item::Blank : Item::Sign, "", {}, {}};
    if (item.type == Item::Sign) item.text = key;
    if (caret.selected) items[caret.index - 1] = item;
    else items.insert(items.begin() + caret.index++, item);
    caret.selected = false;
    if (key == "fraction") caret = {caret.row, caret.index - 1, false, 0, false};
}

std::string Editor::state() const {
    std::string off;
    for (const char* key : kKeys)
        if (!canPress(key)) off += (off.empty() ? "" : ", ") + quoted(key);
    auto is = [](bool b) { return b ? "true" : "false"; };
    return describe(sum) + ", \"latex\": " + quoted(latex()) + ", \"off\": [" + off + "], \"row\": " + std::to_string(caret.row) + ", \"fraction\": " + std::to_string(caret.fraction) +
           ", \"bottom\": " + is(caret.bottom) + ", \"index\": " + std::to_string(caret.index) + ", \"selected\": " + is(caret.selected) + "}";
}

}  // namespace mathocr
