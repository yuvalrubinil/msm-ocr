#pragma once
#include <string>
#include <vector>

namespace mathocr {

// The LaTeX that the engine writes (see latex() in to_json/group.cpp), to draw and to edit. Not all of LaTeX.

// One symbol, which can be tapped. Digits are one by one. A fraction's empty part is a blank.
struct Item {
    enum Type { Sign, Blank, Fraction } type;
    std::string text;  // of a sign: a digit, . + − × ÷ = ≈ < > ( or ), or ○: the gap for a < or >
    std::vector<Item> top, bottom;
};

struct Row {
    bool line;  // the line above the answer of a vertical exercise
    std::vector<Item> items;
};

struct Sum {
    bool vertical = false;
    // Of a long division, how its bar is drawn: "longdiv" 4)84, "left" 4|84 or "right" 84|4. Its rows are always
    // three: the answer, the divisor and the dividend.
    std::string division;
    std::vector<Row> rows;
};

Sum parseLatex(const std::string& latex);
std::string toLatex(const Sum& sum);

// For the screen, as JSON:
//   vertical, rows      null is the line; a symbol is "5", "" (a blank) or {"top": [...], "bottom": [...]}
//   division            "" or how a long division's bar is drawn, as in Sum
//   width, height       at font size 1
//   spoken              for screen readers
std::string drawing(const std::string& latex);

// An exercise while the user fixes it.
class Editor {
public:
    explicit Editor(const std::string& latex);

    // The caret is before symbol `index` of a row, or of one part of a fraction in it.
    // With `selected`, the symbol before it is selected instead.
    struct Caret {
        int row = 0, fraction = -1;  // which symbol of the row is the fraction; -1: in the row itself
        bool bottom = false;
        int index = 0;
        bool selected = false;
    };
    void place(const Caret& caret);

    // A digit, . + − × ÷ = ≈ < > ( ) or "blank", "fraction", "delete", "left", "right"
    void press(const std::string& key);
    bool canPress(const std::string& key) const;

    std::string latex() const { return toLatex(sum); }  // empty if there's nothing left
    // What drawing() gives, and: latex; off, the keys that can't be pressed; and the caret
    std::string state() const;

private:
    bool valid(const Caret& caret) const;
    std::vector<Item>& field();

    Sum sum;
    Caret caret;
};

}  // namespace mathocr
