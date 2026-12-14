// What the scanner does with what the engine reads: which exercise it's pointed at, and fixing one.
#include <cstdio>
#include <string>
#include <vector>
#include "editor.h"
#include "focus.h"

using namespace mathocr;

static int failures = 0;

static void same(const char* name, const std::string& got, const std::string& want) {
    if (got == want) return;
    failures++;
    printf("FAILED: %s\n  want %s\n  got  %s\n", name, want.c_str(), got.c_str());
}

static Exercise at(const std::string& latex, int x = 450, int y = 480) {
    Exercise e{};
    e.latex = latex, e.box = {x, y, 100, 40};
    return e;
}

static std::string latexOf(const std::optional<Target>& t) { return t ? t->latex : "."; }

// What's shown as pictures come in. '.' is a picture with nothing in it.
static std::string watch(const std::string& seen) {
    Focus f;
    std::string out;
    for (char c : seen) out += latexOf(f.look(c == '.' ? std::vector<Exercise>{} : std::vector<Exercise>{at(std::string(1, c))}, 1000, 1000));
    return out;
}

static void focus() {
    same("appears at the second look", watch("aaaa"), ".aaa");
    same("one misread", watch("aabaa"), ".aaaa");
    same("one miss", watch("aa.aa"), ".aaaa");
    same("never the same twice", watch("abcde"), ".....");
    same("gone", watch("aaa....."), ".aaaaa..");
    same("the next exercise", watch("aaaabbbb"), ".aaaaaab");
    same("no flicker", watch("abababab"), "..aaaaaa");

    Focus f;
    auto look = [&](std::vector<Exercise> e) { return latexOf(f.look(e, 1000, 1000)); };
    const Exercise middle = at("m");
    for (int i = 0; i < 3; i++) look({at("a", 100, 100), middle, at("c", 900, 900)});
    same("the middle one", look({at("a", 100, 100), middle}), "m");
    same("a tap shows at once", latexOf(f.tap(.12, .17)), "a");
    for (int x = 120; x <= 600; x += 20) same("follows it", look({at("a", x, 100), middle}), "a");
    same("doesn't jump when it's missed", look({middle}), "a");
    for (int i = 0; i < 8; i++) look({middle});
    same("still waiting", f.tapped() ? "yes" : "no", "yes");
    for (int i = 0; i < 4; i++) look({middle});
    same("back to the middle", look({middle}), "m");
    same("the tap is forgotten", f.tapped() ? "yes" : "no", "no");

    // Two exercises one above the other, close together.
    Focus g;
    auto see = [&](std::vector<Exercise> e) { return latexOf(g.look(e, 1000, 1000)); };
    const Exercise top = at("t", 400, 400), under = at("u", 400, 455);
    for (int i = 0; i < 3; i++) see({top, under});
    same("the tap takes the one under the finger", latexOf(g.tap(.45, .43)), "t");
    same("follows it", see({top, under}), "t");
    same("not its neighbor when it's missed", see({under}), "t");
    same("still not", see({under}), "t");
    same("and it's back", see({top, under}), "t");

    Focus h;
    auto view = [&](std::vector<Exercise> e) { return latexOf(h.look(e, 1000, 1000)); };
    for (int i = 0; i < 3; i++) view({top, under});
    same("nothing read under the finger: wait", latexOf(h.tap(.45, .58)), ".");
    same("it's read now", view({top, under, at("v", 400, 560)}), "v");

    // Maybe an exercise ("4·3−10", no "="): only where the user taps.
    Exercise maybe = at("g", 400, 300);
    maybe.guessed = true;
    Focus k;
    auto scan = [&](std::vector<Exercise> e) { return latexOf(k.look(e, 1000, 1000)); };
    for (int i = 0; i < 3; i++) scan({maybe, under});
    same("not without a tap", scan({maybe, under}), "u");
    same("a tap shows it", latexOf(k.tap(.45, .32)), "g");
    same("and follows it", scan({maybe, under}), "g");

    // Tap 1), then 3), then 5): each tap moves to the one under the finger.
    Focus m;
    std::vector<Exercise> sheet = {at("1", 400, 100), at("3", 400, 250), at("5", 400, 400)};
    sheet[0].guessed = true;
    for (int i = 0; i < 3; i++) m.look(sheet, 1000, 1000);
    for (auto [y, want] : {std::pair{.12, "1"}, {.27, "3"}, {.42, "5"}, {.12, "1"}}) {
        same("a tap moves it", latexOf(m.tap(.45, y)), want);
        same("and it stays", latexOf(m.look(sheet, 1000, 1000)), want);
    }
    same("a tap between them waits", latexOf(m.tap(.45, .2)), ".");
    same("for the tapped one only", latexOf(m.look(sheet, 1000, 1000)), ".");
}

static std::string type(const std::string& latex, const std::vector<std::string>& keys, int row = -1, int item = -1) {
    Editor e(latex);
    if (row >= 0) e.place({row, -1, false, item + 1, true});  // tap a symbol
    for (auto& k : keys) e.press(k);
    return e.latex();
}

static void editing() {
    const std::string vertical = "\\begin{array}{r} 23 \\\\ + 45 \\\\ \\hline \\end{array}";
    for (std::string latex : {std::string("12 - 3 = \\square"), std::string("84 \\div 4 = 21"), std::string("3.5 + 2.1 ="), std::string("23 \\times 4 = 92"),
                              std::string("\\frac{2}{8} = \\frac{\\square}{4}"), std::string("\\square = \\frac{2}{8} + \\frac{14}{8}"), vertical,
                              std::string("\\begin{array}{r} 23 \\\\ + 45 \\\\ \\hline 68 \\end{array}"), std::string("\\begin{array}{r} 11 \\\\ + 23 \\\\ + 45 \\\\ \\hline \\end{array}"),
                              std::string("2\\frac{3}{4} + 1\\frac{1}{4} = \\square"), std::string("\\frac{3}{4} \\bigcirc \\frac{2}{3}"),
                              std::string("0.45 < 0.5"), std::string("4 \\times 6 > 20"), std::string("7 \\times ( 10 + 3 ) = 7 \\times 10 + 7 \\times 3 = 91"), std::string("608 + 391 \\approx 1000"),
                              std::string("\\begin{array}{r} 21 \\\\ 4 \\enclose{longdiv}{84} \\end{array}"), std::string("\\begin{array}{r} 4 \\enclose{left,top}{8.4} \\end{array}"),
                              std::string("\\begin{array}{rl} 21 & \\\\ \\enclose{top,right}{84} & 4 \\end{array}"), std::string("\\begin{array}{rl} \\enclose{top,right}{84} & 4 \\end{array}")})
        same("editing nothing changes nothing", type(latex, {}), latex);

    const std::string sum = "12 + 3 = 15";
    const std::vector<std::string> far(20, "left");
    same("another digit", type(sum, {"7"}, 0, 1), "17 + 3 = 15");
    same("two digits", type(sum, {"7", "8"}, 0, 1), "178 + 3 = 15");
    same("another operator", type(sum, {"×"}, 0, 2), "12 \\times 3 = 15");
    same("minus", type(sum, {"−"}, 0, 2), "12 - 3 = 15");
    same("remove one", type(sum, {"delete"}, 0, 0), "2 + 3 = 15");
    same("a blank", type(sum, {"delete", "delete", "blank"}), "12 + 3 = \\square");
    same("remove all", type(sum, std::vector<std::string>(20, "delete")), "");
    auto start = far;
    start.push_back("9");
    same("at the start", type(sum, start), "912 + 3 = 15");
    same("at the end", type(sum, {"right", "right", "9"}), "12 + 3 = 159");
    same("unknown keys", type(sum, {"x", "", "\\"}), sum);

    same("fraction", type("1 +", {"fraction", "2"}), "1 + \\frac{2}{\\square}");
    same("its bottom", type("1 +", {"fraction", "2", "right", "1", "4"}), "1 + \\frac{2}{14}");
    same("only numbers in it", type("1 +", {"fraction", "2", "+", "fraction", "=", "("}), "1 + \\frac{2}{\\square}");
    same("brackets", type("2 \\times", {"(", "4", "+", "9", ")", "="}), "2 \\times ( 4 + 9 ) =");
    same("brackets as read", type("2 \\times ( 4 + 9 ) =", {"delete", "delete", "delete"}), "2 \\times ( 4 +");
    same("after it", type("1 +", {"fraction", "2", "right", "4", "right", "="}), "1 + \\frac{2}{4} =");
    same("remove it from inside", type("1 +", {"fraction", "2", "delete", "delete"}), "1 +");
    same("the first press selects it", type("1 +", {"fraction", "2", "right", "4", "right", "delete"}), "1 + \\frac{2}{4}");
    same("the second removes it", type("1 +", {"fraction", "2", "right", "4", "right", "delete", "delete"}), "1 +");

    same("an answer", type(vertical, {"6", "8"}), "\\begin{array}{r} 23 \\\\ + 45 \\\\ \\hline 68 \\end{array}");
    same("vertical, another operator", type(vertical, {"−"}, 1, 0), "\\begin{array}{r} 23 \\\\ - 45 \\\\ \\hline \\end{array}");
    same("vertical has no fractions", type(vertical, {"fraction", "="}), vertical);
    same("vertical has no comparisons", type(vertical, {"<", ">", "≈"}), vertical);

    const std::string round = "\\begin{array}{r} 4 \\enclose{longdiv}{84} \\end{array}", right = "\\begin{array}{rl} \\enclose{top,right}{84} & 4 \\end{array}";
    same("long division: the answer", type(round, {"2", "1"}), "\\begin{array}{r} 21 \\\\ 4 \\enclose{longdiv}{84} \\end{array}");
    same("long division on the right: the answer", type(right, {"2", "1"}), "\\begin{array}{rl} 21 & \\\\ \\enclose{top,right}{84} & 4 \\end{array}");
    same("long division: the divisor", type(round, {"7"}, 1, 0), "\\begin{array}{r} 7 \\enclose{longdiv}{84} \\end{array}");
    same("long division: the dividend", type(right, {"9"}, 2, 1), "\\begin{array}{rl} \\enclose{top,right}{89} & 4 \\end{array}");
    same("long division: a decimal", type(round, {"2", ".", "1"}), "\\begin{array}{r} 2.1 \\\\ 4 \\enclose{longdiv}{84} \\end{array}");
    same("long division: only numbers", type(round, {"+", "×", "=", "fraction", "blank", "(", "<"}), round);
    same("long division: across", type(round, {"right", "3"}), "\\begin{array}{r} 34 \\enclose{longdiv}{84} \\end{array}");
    same("long division: remove all", type(round, {"right", "right", "delete", "right", "right", "right", "delete", "delete"}), "");
    same("long division: no divisor", type(right, {"right", "right", "right", "right", "right", "delete"}), "\\begin{array}{rl} \\enclose{top,right}{84} & \\end{array}");

    const std::string circle = "\\frac{3}{4} \\bigcirc \\frac{2}{3}";
    same("fill the circle", type(circle, {"<"}, 0, 1), "\\frac{3}{4} < \\frac{2}{3}");
    same("fill the circle with the other sign", type(circle, {">"}, 0, 1), "\\frac{3}{4} > \\frac{2}{3}");
    same("a typed comparison", type("0.45", {"<", "0", ".", "5"}), "0.45 < 0.5");
    same("not in a fraction", type("1 +", {"fraction", "2", "<", "≈"}), "1 + \\frac{2}{\\square}");
    same("several =", type("7 \\times ( 10 + 3 ) =", {"7", "×", "1", "0", "+", "7", "×", "3", "=", "9", "1"}), "7 \\times ( 10 + 3 ) = 7 \\times 10 + 7 \\times 3 = 91");
    same("estimation", type("608 + 391", {"≈", "1", "0", "0", "0"}), "608 + 391 \\approx 1000");
    same("a mixed number", type("", {"2", "fraction", "3", "right", "4"}), "2\\frac{3}{4}");
    same("change its whole number", type("2\\frac{3}{4} + 1", {"5"}, 0, 0), "5\\frac{3}{4} + 1");
    same("a number, a sign, a fraction isn't mixed", type("2 \\times", {"fraction", "3", "right", "4"}), "2 \\times \\frac{3}{4}");

    Editor e(sum);
    for (Editor::Caret bad : {Editor::Caret{5, -1, false, 0, false}, {-1, -1, false, 0, false}, {0, 0, true, 0, false}, {0, -1, false, 99, false}, {0, -1, false, 0, true}}) e.place(bad);
    e.press("9");
    same("a caret that's nowhere", e.latex(), "12 + 3 = 159");

    for (const char* bad : {"", "\\frac", "\\frac{1", "}{", "\\hline", "\\begin{array}{r}", "\\begin{", "\\", "\\\\ \\hline \\\\", "\\enclose", "\\enclose{", "\\enclose{longdiv}{8", "4 \\enclose{x}{} \\\\ \\\\ &"}) {
        Editor broken(bad);  // must not crash
        for (auto& k : {"1", "left", "left", "fraction", "delete", "delete", "right"}) broken.press(k);
        drawing(bad);
    }
    auto spoken = [](const std::string& latex) {
        std::string d = drawing(latex);
        size_t at = d.find("\"spoken\": \"") + 11;
        return d.substr(at, d.find('"', at) - at);
    };
    same("spoken: a mixed number", spoken("2\\frac{3}{4} + 1"), "2 and 3/4 + 1");
    same("spoken: the circle", spoken("\\frac{3}{4} \\bigcirc \\frac{2}{3}"), "3/4 _ 2/3");
    same("spoken: ≈", spoken("48 \\approx 50"), "48 ≈ 50");
    same("spoken: long division", spoken("\\begin{array}{r} 4 \\enclose{longdiv}{84} \\end{array}"), "84 ÷ 4 = _");
    same("drawing: long division", drawing("\\begin{array}{rl} 21 & \\\\ \\enclose{top,right}{84} & 4 \\end{array}"),
         "{\"vertical\": false, \"division\": \"right\", \"width\": 2.86, \"height\": 2.90, \"spoken\": \"84 ÷ 4 = 21\", \"rows\": [[\"2\", \"1\"], [\"4\"], [\"8\", \"4\"]]}");
    same("drawing: the circle is a sign", drawing("1 \\bigcirc 2").find("[\"1\", \"○\", \"2\"]") != std::string::npos ? "yes" : drawing("1 \\bigcirc 2"), "yes");
    same("drawing", drawing("\\frac{12}{36} = \\frac{\\square}{3}"),
         "{\"vertical\": false, \"division\": \"\", \"width\": 4.86, \"height\": 2.90, \"spoken\": \"12/36 = _/3\", \"rows\": [[{\"top\": [\"1\", \"2\"], \"bottom\": [\"3\", \"6\"]}, \"=\", {\"top\": [], \"bottom\": [\"3\"]}]]}");
    same("state", Editor(vertical).state(),
         "{\"vertical\": true, \"division\": \"\", \"width\": 2.64, \"height\": 4.10, \"spoken\": \"23 + 45 =\", \"rows\": [[\"2\", \"3\"], [\"+\", \"4\", \"5\"], null, []], "
         "\"latex\": \"\\\\begin{array}{r} 23 \\\\\\\\ + 45 \\\\\\\\ \\\\hline \\\\end{array}\", \"off\": [\"=\", \"≈\", \"<\", \">\", \"fraction\"], \"row\": 3, \"fraction\": -1, \"bottom\": false, \"index\": 0, \"selected\": false}");
}

int main() {
    focus();
    editing();
    printf(failures ? "%d failed\n" : "all passed\n", failures);
    return failures != 0;
}
