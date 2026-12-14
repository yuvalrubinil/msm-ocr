// Lays out symbols by hand and checks which exercises grouping sees.
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "to_json/group.h"

using mathocr::Token;

static int failures = 0;

struct Page {
    std::vector<Token> tokens;
    // Characters in a row, digits 40 high. 'x' = times dot at mid-height, '.' = dot on the baseline,
    // '~' = the CNN's ≈, 'o' = an empty circle, as the CNN reads it: a round 0.
    Page& put(const std::string& s, double x, double y) {
        for (char c : s) {
            Token k{};
            k.ch = c, k.x = x, k.w = 24, k.confidence = 1, k.digit = c, k.digitConfidence = 1;
            switch (c) {
                case ' ': x += 60; continue;
                case '-': k.y = y + 18, k.h = 4; break;
                case '=': k.y = y + 14, k.h = 12; break;
                case '+': case '*': case '<': case '>': k.y = y + 8, k.h = 24; break;
                case '~': k.y = y + 14, k.h = 12; break;
                case 'o': k.ch = '0', k.y = y - 4, k.h = 48, k.w = 48; break;
                case '.': k.ch = '.', k.y = y + 35, k.h = 5, k.w = 5; break;
                case 'x': k.ch = '.', k.y = y + 18, k.h = 5, k.w = 5; break;
                case ':': k.ch = '/', k.y = y + 10, k.h = 20, k.w = 5, k.sure = true; break;
                case '(': case ')': k.y = y - 5, k.h = 50, k.w = 14; break;
                case '#': k.y = y, k.h = 44, k.digit = '4', k.digitConfidence = .01; break;  // the CNN couldn't name it
                default: k.y = y, k.h = 40;
            }
            tokens.push_back(k);
            x += k.w + 10;
        }
        return *this;
    }
    // Small raised digits, an exponent: their top level with the row's digits, half as tall.
    Page& raised(const std::string& s, double x, double y) {
        for (char c : s) {
            Token k{};
            k.ch = c, k.x = x, k.y = y - 2, k.w = 14, k.h = 22, k.confidence = 1, k.digit = c, k.digitConfidence = 1;
            tokens.push_back(k);
            x += 20;
        }
        return *this;
    }
    Page& line(double x, double y, double w) {
        Token k{};
        k.ch = '-', k.x = x, k.y = y, k.w = w, k.h = 4, k.confidence = 1;
        tokens.push_back(k);
        return *this;
    }
    // Turn the page by some degrees.
    Page& tilt(double degrees) {
        double a = degrees * 3.14159265 / 180;
        for (Token& k : tokens) {
            double cx = k.x + k.w / 2, cy = k.y + k.h / 2;
            double nx = cx * std::cos(a) - cy * std::sin(a), ny = cx * std::sin(a) + cy * std::cos(a);
            k.x = nx - k.w / 2, k.y = ny - k.h / 2;
            if (k.ch == '-') k.angle = degrees;
        }
        return *this;
    }
};

static void check(const char* name, const std::vector<std::string>& want, const Page& page) {
    std::vector<std::string> got;
    for (auto& e : mathocr::group(page.tokens)) got.push_back(e.guessed ? "guess " + e.text : e.text);
    if (got == want) return;
    failures++;
    printf("FAILED: %s\n", name);
    for (auto& w : want) printf("  want %s\n", w.c_str());
    for (auto& g : got) printf("  got  %s\n", g.c_str());
}

static Page vertical() { return Page().put("23", 200, 100).put("+", 150, 160).put("45", 200, 160).line(140, 210, 130); }

int main() {
    check("nothing", {}, Page());
    check("only numbers", {}, Page().put("10 25", 100, 100));
    check("horizontal", {"12+34=46"}, Page().put("12+34=46", 100, 100));
    check("no answer", {"12-3="}, Page().put("12-3=", 100, 100));
    check("question mark", {"12-3=_"}, Page().put("12-3=?", 100, 100));
    check("empty line", {"12+3=_"}, Page().put("12+3=", 100, 100).line(290, 138, 120));
    check("answer on the left", {"_=23*4"}, Page().put("?=23x4", 100, 100));
    check("missing number", {"6*_=42"}, Page().put("6*?=42", 100, 100));
    // Several "=": each side can be a calculation, as in the distributive law.
    check("several =", {"7*(10+3)=7*10+7*3=91"}, Page().put("7*(10+3)=7*10+7*3=91", 100, 100));
    check("several =, no answer", {"7*(10+3)=7*10+7*3="}, Page().put("7*(10+3)=7*10+7*3=", 100, 100));
    check("several =, blanks", {"6*14=6*10+6*_=_"}, Page().put("6*14=6*10+6*?=?", 100, 100));
    check("several =, blank steps", {"6*14=_+_=84"}, Page().put("6*14=?+?=84", 100, 100));
    check("step by step", {"4+3*5=4+15=19"}, Page().put("4+3*5=4+15=19", 100, 100));
    check("a number in the middle", {"3*4=12=10+2"}, Page().put("3*4=12=10+2", 100, 100));
    check("balance", {"7+5=10+_"}, Page().put("7+5=10+?", 100, 100));
    check("a calculation on each side", {"8+4=6+6"}, Page().put("8+4=6+6", 100, 100));
    check("two exercises in a row stay two", {"12+3=15", "4+5=9"}, Page().put("12+3=15  4+5=9", 100, 100));
    check("two exercises, the second with no answer", {"12+3=15", "4+5="}, Page().put("12+3=15  4+5=", 100, 100));
    check("an unusual ? on the left is a blank", {"_=23*4"}, Page().put("#=23x4", 100, 100));
    check("and on the right", {"23*4=_"}, Page().put("23x4=#", 100, 100));
    check("and a missing number", {"6*_=42"}, Page().put("6*#=42", 100, 100));
    check("but not right after a digit", {}, Page().put("12+3#=15", 100, 100));
    check("missing first number", {"_+5=12"}, Page().put("?+5=12", 100, 100));
    check("missing number in a chain", {"2+_+4=9"}, Page().put("2+?+4=9", 100, 100));
    check("missing number, divide", {"84/_=21"}, Page().put("84:?=21", 100, 100));
    check("missing number as a line", {"6*_=42"}, Page().put("6*", 100, 100).line(178, 138, 90).put("=42", 290, 100));
    check("missing first number as a line", {"_+5=12"}, Page().line(100, 138, 90).put("+5=12", 210, 100));
    check("missing number needs the =", {}, Page().put("6*?", 100, 100));
    check("a minus without = is a guess", {"guess 4*3-10"}, Page().put("4*3-10", 100, 100));
    check("so is a divide", {"guess 84/4"}, Page().put("84:4", 100, 100));
    check("plus and times without = are sure", {"13+7*8"}, Page().put("13+7*8", 100, 100));
    check("brackets hide their minus", {"(13+7)*(8-5)", "4*(3-10)"}, Page().put("(13+7)*(8-5)", 100, 100).put("4*(3-10)", 100, 300));
    check("only missing numbers", {}, Page().put("?+?=", 100, 100));
    check("two exercises, the second missing a number", {"12-3=_", "_+5=12"}, Page().put("12-3=?", 100, 100).put("?+5=12", 400, 100));
    check("brackets last", {"2*(4+9)=13"}, Page().put("2*(4+9)=13", 100, 100));
    check("brackets first", {"(8-2)*5="}, Page().put("(8-2)*5=", 100, 100));
    check("brackets, no answer yet", {"(14-10)*5=_"}, Page().put("(14-10)*5=?", 100, 100));
    check("brackets in a chain", {"3+(4-1)*2=9"}, Page().put("3+(4-1)*2=9", 100, 100));
    check("brackets in brackets", {"((2+3)*4)/2=10"}, Page().put("((2+3)*4):2=10", 100, 100));
    check("a missing number in brackets", {"(_+3)*2=10"}, Page().put("(?+3)*2=10", 100, 100));
    check("answer on the left, with brackets", {"_=2*(4+9)"}, Page().put("?=2*(4+9)", 100, 100));
    check("a lone ( is a 1", {"14+5=19"}, Page().put("(4+5=19", 100, 100));
    check("a lone ) is a 1", {"4+7=11"}, Page().put("4+7=1)", 100, 100));
    check("divide", {"8/2=4"}, Page().put("8:2=4", 100, 100));
    check("chain", {"1+2+3=6"}, Page().put("1+2+3=6", 100, 100));
    check("label on the left", {"4+5=9"}, Page().put("3. 4+5=9", 100, 100));
    check("label on the right", {"4+5=9"}, Page().put("4+5=9 .3", 100, 100));
    check("two in a row", {"1+2=3", "4+5=9"}, Page().put("1+2=3", 100, 100).put("4+5=9", 500, 100));
    check("vertical", {"23+45="}, vertical());
    check("vertical with answer", {"23+45=68"}, vertical().put("68", 200, 230));
    check("a calculation over a number", {"((16+4)*18)/6"}, Page().put("(16+4)*18", 100, 100).line(95, 150, 310).put("6", 240, 160));
    check("calculations on both sides, with an answer", {"(25-5*3)/(41-9*4)=2"}, Page().put("25-5*3", 100, 100).line(95, 150, 210).put("41-9*4", 100, 160).put("=2", 330, 132));
    check("a number over a number is the usual fraction", {"3/4+1/4=1"}, Page().put("3", 100, 100).line(95, 150, 34).put("4", 100, 160).put("+", 150, 132).put("1", 190, 100).line(185, 150, 34).put("4", 190, 160).put("=1", 240, 132));
    check("vertical, brackets", {"23+(45)=68"}, Page().put("23", 200, 100).put("+", 130, 160).put("(", 170, 160).put("45", 200, 160).put(")", 270, 160).line(120, 210, 170).put("68", 200, 230));
    check("vertical, one bracket is left out", {"23+45=68"}, Page().put("23", 200, 100).put("+", 130, 160).put("(", 170, 160).put("45", 200, 160).line(120, 210, 170).put("68", 200, 230));
    check("vertical, tilted", {"23+45=68"}, vertical().put("68", 200, 230).tilt(8));
    check("three numbers", {"11+23+45="}, vertical().put("11", 200, 40));
    check("empty answer above another exercise", {"23+45=", "6+7=13"}, vertical().put("6+7=13", 150, 250));
    check("fractions", {"2/8+4/8="}, Page().put("2", 206, 70).line(200, 118, 36).put("8", 206, 130).put("+", 260, 100)
                                         .put("4", 316, 70).line(310, 118, 36).put("8", 316, 130).put("=", 370, 100));
    check("a box joined to its fraction bar is a blank numerator", {"1/3+_/6=1"},
          Page().put("1", 100, 100).line(95, 150, 34).put("3", 100, 160).put("+", 150, 132).put("?", 190, 112).put("6", 190, 160).put("=1", 240, 132));
    check("a minus before a fraction", {"1-3/8="}, Page().put("1", 100, 132).put("-", 140, 132).put("3", 190, 100).line(185, 150, 34).put("8", 190, 160).put("=", 240, 132));
    auto frac = [](Page p, const std::string& n, const std::string& d, double x) {
        return p.put(n, x + 6, 70).line(x, 118, 36).put(d, x + 6, 130);
    };
    check("equal fractions", {"2/8=1/4"}, frac(frac(Page(), "2", "8", 200).put("=", 260, 100), "1", "4", 310));
    check("blank numerator", {"2/8=_/4"}, frac(frac(Page(), "2", "8", 200).put("=", 260, 100), "", "4", 310));
    check("blank denominator, spaced out", {"2/8=1/_"}, frac(frac(Page(), "2", "8", 200).put("=", 360, 100), "1", "", 520));
    check("whole fraction blank", {"_=2/8"}, frac(Page().put("?=", 100, 100), "2", "8", 180));
    check("three equal fractions", {"1/2=2/4=4/8"}, frac(frac(frac(Page(), "1", "2", 200).put("=", 260, 100), "2", "4", 310).put("=", 370, 100), "4", "8", 420));
    check("a number equals a number", {}, Page().put("7=7", 100, 100));
    // A mixed number: a whole number, and right after it a smaller fraction, level with its bar.
    auto mixed = [](Page p, const std::string& whole, const std::string& n, const std::string& d, double x) {
        p.put(whole, x, 96);
        x += whole.size() * 34 + 4;
        for (auto [s, y] : {std::make_pair(n, 89.), std::make_pair(d, 126.)})
            for (size_t i = 0; i < s.size(); i++) {
                Token k{};
                k.ch = s[i], k.x = x + 2 + i * 17, k.y = y, k.w = 14, k.h = 24, k.confidence = 1, k.digit = s[i], k.digitConfidence = 1;
                p.tokens.push_back(k);
            }
        return p.line(x, 118, 17 * std::max(n.size(), d.size()) + 4);
    };
    check("mixed numbers", {"2 3/4+1 1/4="}, mixed(mixed(Page(), "2", "3", "4", 100).put("+", 180, 108), "1", "1", "4", 230).put("=", 310, 108));
    check("a mixed number times a number", {"1 1/2*4=6"}, mixed(Page(), "1", "1", "2", 100).put("*4=6", 180, 96));
    check("a mixed number with two digits", {"12 2/3-8 4/5="}, mixed(mixed(Page(), "12", "2", "3", 100).put("-", 215, 108), "8", "4", "5", 260).put("=", 340, 108));
    // Some fonts make the whole number as tall as the fraction's digits, or a little smaller.
    auto even = [](Page p, double whole, double gap, double x) {  // 1 2/3, the 1 `whole` times as tall
        Token k{};
        k.ch = k.digit = '1', k.x = x, k.w = 12, k.h = 40 * whole, k.y = 120 - k.h / 2, k.confidence = k.digitConfidence = 1;
        p.tokens.push_back(k);
        x += 12 + gap;
        return p.put("2", x + 3, 76).line(x, 118, 30).put("3", x + 3, 124);
    };
    check("a whole number as tall as the fraction", {"1 2/3*4="}, even(Page(), 1, 8, 100).put("*4=", 170, 100));
    check("a little smaller", {"1 2/3*4="}, even(Page(), .85, 8, 100).put("*4=", 170, 100));
    check("as tall, but apart, isn't mixed", {"2/3*4="}, even(Page(), 1, 30, 78).put("*4=", 170, 100));
    check("much smaller isn't mixed", {"2/3*4="}, even(Page(), .6, 8, 100).put("*4=", 170, 100));
    check("a number times a fraction isn't mixed", {"2*3/4="}, frac(Page().put("2*", 100, 100), "3", "4", 200).put("=", 260, 100));
    check("a fraction as big as the number before it isn't mixed", {"3/4=6/8"}, frac(frac(Page(), "3", "4", 200).put("=", 260, 100), "6", "8", 310));
    // Comparisons.
    check("greater than, with a calculation", {"4*6>20"}, Page().put("4*6>20", 100, 100));
    check("less than", {"9<12"}, Page().put("9<12", 100, 100));
    check("an empty circle between fractions", {"3/4?2/3"}, frac(frac(Page(), "3", "4", 200).put("o", 270, 100), "2", "3", 350));
    check("an empty box", {"4*6?25"}, Page().put("4*6", 100, 100).put("?", 230, 100).put("25", 290, 100));
    check("a 0 inside numbers isn't a circle", {"10+20=30"}, Page().put("10+20=30", 100, 100));
    check("a mark crowded against a number isn't a gap", {}, Page().put("172", 100, 100).put("?", 196, 100).put("4", 236, 100));
    // ≈, from the CNN as '~'
    check("estimation", {"608+391~1000"}, Page().put("608+391~1000", 100, 100));
    check("estimation, blank", {"48*21~_"}, Page().put("48*21~?", 100, 100));
    check("rounding, answer on the left", {"_~43"}, Page().line(100, 138, 90).put("~43", 205, 100));
    check("rounding, answered", {"40~43"}, Page().put("40~43", 100, 100));
    check("rounding, answer on the right", {"43~_"}, Page().put("43~?", 100, 100));
    check("a fraction to the nearest whole number", {"7/9~_"}, frac(Page(), "7", "9", 200).put("~", 260, 100).line(310, 138, 100));
    // Like put(), but ',' on the baseline, and dots tight between digits.
    auto tight = [](Page p, const std::string& s, double x, double y) {
        for (char c : s) {
            if (c == '.' || c == ',') {
                Token k{};
                k.ch = c, k.x = x - 7, k.y = y + 35, k.w = 5, k.h = c == '.' ? 5 : 12;
                p.tokens.push_back(k);
                x += 6;
                continue;
            }
            p.put(std::string(1, c), x, y);
            x += 34;
        }
        return p;
    };
    check("decimals", {"3.5+12.25=15.75"}, tight(Page(), "3.5+12.25=15.75", 100, 100));
    check("decimals, answer on the left", {"7.5=3.5+4"}, tight(Page(), "7.5=3.5+4", 100, 100));
    check("comparing decimals", {"0.45<0.5"}, tight(Page(), "0.45<0.5", 100, 100));
    check("an empty circle between decimals", {"0.45?0.5"}, tight(tight(Page(), "0.45", 100, 100).put("o", 230, 100), "0.5", 320, 100));
    check("rounding a decimal", {"0.1~0.12"}, tight(Page(), "0.1~0.12", 100, 100));
    check("decimals, vertical", {"3.5+2.1=5.6"}, tight(tight(tight(Page().put("+", 150, 160).line(140, 215, 150), "3.5", 200, 100), "2.1", 200, 160), "5.6", 200, 230));
    check("a decimal and a times dot", {"3.5*4="}, tight(Page(), "3.5", 100, 100).put("x4=", 180, 100));
    check("a comma is only for thousands", {"1250+35="}, tight(Page(), "1,250+3,5=", 100, 100));
    auto comma = [&](Page p) {  // seen as a tall dot
        for (Token& k : p.tokens)
            if (k.ch == ',') k.ch = '.', k.w = 2, k.h = 6;
        return p;
    };
    check("a comma seen as a dot", {"8659+3="}, comma(tight(Page(), "8,659+3=", 100, 100)));
    check("a comma seen as a dot, vertical", {"8659-1568="}, comma(tight(tight(Page().put("-", 140, 160).line(130, 215, 180), "8,659", 180, 100), "1,568", 180, 160)));
    check("a label is not a decimal", {"4+5=9"}, Page().put("3.", 100, 100).put("4+5=9", 180, 100));
    auto flag = [](Page p) {  // the flag at the top of the 1 in 14, come apart from it
        Token k{};
        k.ch = '.', k.x = 160, k.y = 100, k.w = 12, k.h = 12, k.confidence = 1;
        p.tokens.push_back(k);
        return p;
    };
    check("the flag of a 1 is not a decimal point", {"4*14=56"}, flag(Page().put("4*14=56", 100, 100)));
    auto division = [](const std::string& answer) {  // 84 | 4
        Page p = Page().line(200, 190, 90).put("84", 205, 205).put("4", 310, 205);
        Token bar{};
        bar.ch = '1', bar.x = 284, bar.y = 190, bar.w = 5, bar.h = 66, bar.confidence = 1, bar.digit = '1', bar.digitConfidence = 1;
        p.tokens.push_back(bar);
        return p.put(answer, 205, 140);
    };
    check("long division", {"84/4=21"}, division("21"));
    check("long division, unsolved", {"84/4=_"}, division(""));
    Page corner = division("");
    corner.tokens[2].ch = ' ', corner.tokens[2].h = 0;  // without the 4 of 84
    check("stray text in a corner", {}, corner.put("25", 344, 205));
    Page decimal = division("21");
    for (double y : {240., 175.}) {  // 8.4 and 2.1
        Token k{};
        k.ch = '.', k.x = 231, k.y = y, k.w = 5, k.h = 5;
        decimal.tokens.push_back(k);
    }
    check("long division with decimals", {"8.4/4=2.1"}, decimal);
    check("long division, tilted", {"84/4=21"}, division("21").tilt(7));
    check("long division with working", {"84/4=21"}, division("21").put("-", 170, 260).put("8", 205, 260).line(170, 310, 70).put("04", 205, 320)
                                                         .put("-", 205, 375).put("4", 239, 375).line(200, 425, 70).put("0", 239, 435));
    check("long division above another exercise", {"84/4=_", "6+7=13"}, division("").put("6+7=13", 190, 300));
    auto onTheLeft = [](const std::string& answer, char ch, double w) {  // 4 | 84, or 4 ) 84
        Page p = Page().line(200, 190, 90).put("84", 220, 205).put("4", 166, 205);
        Token bar{};
        bar.ch = ch, bar.x = 200 - w / 2, bar.y = 190, bar.w = w, bar.h = 62, bar.confidence = 1, bar.digit = ch, bar.digitConfidence = 1;
        p.tokens.push_back(bar);
        return p.put(answer, 220, 140);
    };
    check("long division, the divisor on the left", {"84/4=21"}, onTheLeft("21", '1', 5));
    check("long division, the divisor on the left, unsolved", {"84/4=_"}, onTheLeft("", '1', 5));
    check("long division with a round bar", {"84/4=21"}, onTheLeft("21", ')', 14));
    check("long division with a round bar, read as a 1", {"84/4=21"}, onTheLeft("21", '1', 14));
    check("long division on the left, tilted", {"84/4=21"}, onTheLeft("21", '1', 5).tilt(7));
    check("long division on the left, with working", {"84/4=21"}, onTheLeft("21", '1', 5).put("-", 190, 260).put("8", 220, 260).line(190, 310, 70)
                                                                      .put("04", 220, 320).put("-", 220, 375).put("4", 254, 375).line(215, 425, 70).put("0", 254, 435));
    auto twelfths = [](Page p) {  // 5/12, its 1 narrow and starting right at the bar, as a long division's bar does
        p.put("5", 222, 70).line(200, 118, 70).put("12", 206, 130);
        p.tokens[p.tokens.size() - 2].w = 6;
        return p;
    };
    check("a fraction is not a long division", {"3+5/12="}, twelfths(Page().put("3+", 100, 100)).put("=", 300, 100));
    check("a whole number written low is not a divisor", {"5/12=", "1+2"}, twelfths(Page().put("1+", 60, 100).put("2", 172, 118)).put("=", 300, 100));
    check("a vertical answer that ends in 1", {"23+48=71"}, Page().put("23", 200, 100).put("+", 150, 160).put("48", 200, 160).line(140, 210, 130)
                                                                  .put("71", 200, 222).put("3", 300, 222));
    auto latex = [](const char* want, const Page& page) {
        auto got = mathocr::group(page.tokens);
        if (got.size() == 1 && got[0].latex == want) return;
        failures++;
        printf("FAILED: latex: want %s, got %s\n", want, got.empty() ? "nothing" : got[0].latex.c_str());
    };
    latex("12 - 3 = \\square", Page().put("12-3=?", 100, 100));
    latex("\\begin{array}{rl} 21 & \\\\ \\enclose{top,right}{84} & 4 \\end{array}", division("21"));
    latex("3.5 + 2.1 =", tight(Page(), "3.5+2.1=", 100, 100));
    latex("\\begin{array}{rl} \\enclose{top,right}{84} & 4 \\end{array}", division(""));
    latex("\\begin{array}{r} 21 \\\\ 4 \\enclose{left,top}{84} \\end{array}", onTheLeft("21", '1', 5));
    latex("\\begin{array}{r} 4 \\enclose{longdiv}{84} \\end{array}", onTheLeft("", ')', 14));
    latex("\\begin{array}{rl} 2.1 & \\\\ \\enclose{top,right}{8.4} & 4 \\end{array}", decimal);
    latex("23 \\times 4 = 92", Page().put("23x4=92", 100, 100));
    latex("7 \\times ( 10 + 3 ) = 7 \\times 10 + 7 \\times 3 = 91", Page().put("7*(10+3)=7*10+7*3=91", 100, 100));
    latex("6 \\times 14 = 6 \\times 10 + 6 \\times \\square = \\square", Page().put("6*14=6*10+6*?=?", 100, 100));
    auto answer = [](const char* name, const char* want, const Page& page) {
        auto got = mathocr::group(page.tokens);
        if (got.size() == 1 && got[0].answer == want) return;
        failures++;
        printf("FAILED: answer: %s: want %s, got %s\n", name, want, got.empty() ? "nothing" : got[0].answer.c_str());
    };
    answer("of a chain, its last side", "19", Page().put("4+3*5=4+15=19", 100, 100));
    answer("a calculation", "10+_", Page().put("7+5=10+?", 100, 100));
    answer("blank at the end", "", Page().put("6*14=6*10+6*?=?", 100, 100));
    latex("\\frac{2}{8} = \\frac{\\square}{4}", frac(frac(Page(), "2", "8", 200).put("=", 260, 100), "", "4", 310));
    latex("2\\frac{3}{4} + 1\\frac{1}{4} =", mixed(mixed(Page(), "2", "3", "4", 100).put("+", 180, 108), "1", "1", "4", 230).put("=", 310, 108));
    latex("\\frac{3}{4} \\bigcirc \\frac{2}{3}", frac(frac(Page(), "3", "4", 200).put("o", 270, 100), "2", "3", 350));
    latex("4 \\times 6 > 20", Page().put("4*6>20", 100, 100));
    latex("608 + 391 \\approx 1000", Page().put("608+391~1000", 100, 100));
    latex("\\square \\approx 43", Page().line(100, 138, 90).put("~43", 205, 100));
    latex("\\begin{array}{r} 23 \\\\ + 45 \\\\ \\hline 68 \\end{array}", vertical().put("68", 200, 230));
    std::vector<mathocr::Exercise> one = mathocr::group(vertical().tokens);
    std::string json = mathocr::toJson(one);
    if (json.find("{\"latex\": \"\\\\begin{array}{r} 23 \\\\\\\\ + 45 \\\\\\\\ \\\\hline \\\\end{array}\", \"box\": [140, 100, 130, 114], \"confidence\": 1.00}") == std::string::npos) {
        failures++;
        printf("FAILED: json\n%s\n", json.c_str());
    }
    std::string guesses = mathocr::toJson(mathocr::group(Page().put("4*3-10", 100, 100).put("12+3=15", 100, 300).tokens));
    if (guesses.find("3 - 10") != std::string::npos || guesses.find("12 + 3 = 15") == std::string::npos) {
        failures++;
        printf("FAILED: json leaves guesses out\n%s\n", guesses.c_str());
    }
    // A minus at the start, or right after an operator, is a sign.
    check("negative number first", {"-6-5=_"}, Page().put("-6-5=?", 100, 100));
    check("negative number after a minus", {"3--14="}, Page().put("3--14=", 100, 100));
    check("negative number in brackets", {"(-3)+5=2"}, Page().put("(-3)+5=2", 100, 100));
    latex("- 6 - 5 = \\square", Page().put("-6-5=?", 100, 100));
    check("a minus before a bracket, on its own, is a guess", {"guess -(4+9)"}, Page().put("-(4+9)", 100, 100));
    // Powers: small raised digits after a number or a bracket.
    check("power", {"2^3=8"}, Page().put("2", 100, 100).raised("3", 128, 100).put("=8", 160, 100));
    check("power, two digits", {"10^12="}, Page().put("10", 100, 100).raised("12", 162, 100).put("=", 210, 100));
    check("power of a bracket", {"(15-11)^2+1="}, Page().put("(15-11)", 100, 100).raised("2", 312, 100).put("+1=", 345, 100));
    check("a power on its own needs the =", {}, Page().put("2", 100, 100).raised("3", 128, 100));
    latex("3 \\times 5^{2} - 21 =", Page().put("3*5", 100, 100).raised("2", 196, 100).put("-21=", 222, 100));
    // Brackets as tall as the fractions in them, which the CNN can't name.
    {
        auto tall = [](Page p, double x) {
            Token k{};
            k.ch = '#', k.x = x, k.y = 60, k.w = 22, k.h = 110, k.confidence = .3, k.digit = '1', k.digitConfidence = .3;
            p.tokens.push_back(k);
            return p;
        };
        Page p = frac(frac(tall(Page(), 100), "1", "2", 134).put("+", 182, 108), "1", "3", 226);
        p = tall(p, 270).put("*2=", 304, 100);
        check("tall brackets around fractions", {"(1/2+1/3)*2="}, p);
        // A power of a tall bracket: its exponent up by the bracket's top, nearly digit-sized.
        Page q = frac(tall(Page(), 100), "3", "5", 134);
        q = tall(q, 182).raised("2", 208, 55);
        q.tokens.back().y = 50, q.tokens.back().h = 30, q.tokens.back().w = 20;
        q.put("=", 250, 100);
        check("power of a tall bracket", {"(3/5)^2="}, q);
    }
    // A division's remainder, in brackets after the answer.
    check("remainder", {"47/5=9(2)"}, Page().put("47:5=9(2)", 100, 100));
    check("blank remainder", {"47/5=_(_)"}, Page().put("47:5=?(?)", 100, 100));
    check("only after a division", {"6*3=18"}, Page().put("6*3=18(2)", 100, 100));
    latex("33 \\div 2 = 16 \\; ( 1 )", Page().put("33:2=16(1)", 100, 100));
    answer("not the remainder", "9", Page().put("47:5=9(2)", 100, 100));
    // Long multiplication: a partial product for each digit of the multiplier, a second line and the total.
    Page steps = Page().put("47", 200, 100).put("*", 150, 160).put("23", 200, 160).line(140, 210, 130)
                     .put("141", 166, 220).put("940", 166, 270).line(120, 320, 150).put("1081", 132, 330);
    check("long multiplication", {"47*23=141+940=1081"}, steps);
    latex("\\begin{array}{r} 47 \\\\ \\times 23 \\\\ \\hline 141 \\\\ 940 \\\\ \\hline 1081 \\end{array}", steps);
    answer("of a long multiplication, the total", "1081", steps);
    printf(failures ? "%d failed\n" : "all passed\n", failures);
    return failures != 0;
}
