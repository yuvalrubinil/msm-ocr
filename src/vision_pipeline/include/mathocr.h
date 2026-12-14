#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace mathocr {

const int kGlyphSize = 32;

struct Box { int x, y, w, h; };

// Bars and dots are recognized by shape. Everything else is a Glyph, for the CNN to name.
enum class Kind { Glyph, Bar, Equals, Divide, Colon, Dot, Comma };

struct Symbol {
    Kind kind;
    Box box;  // in photo pixels
    double angle;  // bars: degrees, 0 = level
    // Glyphs only: what the CNN sees. kGlyphSize x kGlyphSize bytes, 0 = paper, 255 = ink.
    std::vector<uint8_t> image;
};

// rgb: 3 bytes per pixel, rows `stride` bytes apart.
std::vector<Symbol> findSymbols(const uint8_t* rgb, int width, int height, int stride);

const char* kindName(Kind kind);

struct ReadSymbol {
    std::string ch;
    Box box;
    float confidence;
};

// One part of an exercise, as written.
struct Part {
    enum Type { Number, Fraction, Operator, Equals, Blank, Bracket, Compare, Power, Remainder } type;
    // Of a number, + - * /, or ( ). Of a power, its exponent: the 3 of 2³, which follows its number or bracket.
    // Of a remainder, its number, the 2 of "47:5 = 9 (2)", or empty if blank. Of a fraction, its whole number if mixed: the 2 of 2¾. Of Equals, "~" if it's ≈.
    // Of Compare, < or >, or empty: the gap for one, such as an empty circle.
    std::string value;
    std::string numerator, denominator;  // of a fraction; empty if blank
    Box box;
};

struct Exercise {
    std::string layout;                  // "vertical", "horizontal" or "long division"
    std::string text;                    // as written: "23+45=68", "?=23*4", "12/36=_/3", "2*(4+9)=13"
    std::string latex;                   // the same, as LaTeX; \square is a blank, \bigcirc the gap for a < or >
    std::vector<Part> parts;             // the same, part by part
    std::vector<std::string> operands;   // numbers, fractions such as "2/8", or brackets such as "(4+9)"
    std::vector<std::string> operators;  // + - * /, outside brackets
    std::string answer;                  // empty if blank or "?"; "_/3" if part of it is. With several "=", the last side: "91", or "10+_"
    std::string remainder;               // of a division, if written: the 2 of "47:5 = 9 (2)"
    Box box;
    float confidence;  // of its least certain symbol
    std::vector<ReadSymbol> symbols;
    // No "=", and a "-" or "/" that could be a stray mark, as in "4·3−10". Maybe an exercise: the scanner shows it
    // only where the user taps, and toJson() leaves it out.
    bool guessed = false;
};

// The whole pipeline: reads every exercise in a photo. The photo must be the right way up.
class Engine {
public:
    Engine(const std::string& paramPath, const std::string& binPath);
    Engine(const std::string& param, std::vector<uint8_t> bin);  // the contents of the two files
    ~Engine();
    bool ok() const;  // did the model load?
    // With maxPieces, a photo with more pieces than that gives nothing. A live camera also sees carpets and keyboards,
    // which would take seconds to read.
    std::vector<Exercise> read(const uint8_t* rgb, int width, int height, int stride, size_t maxPieces = 0) const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

// For each exercise: its LaTeX, box and confidence. Details are only for our own scoring.
// With guesses, also the exercises that are only shown where the user taps, marked "guessed": true.
std::string toJson(const std::vector<Exercise>& exercises, bool details = false, bool guesses = false);

}  // namespace mathocr
