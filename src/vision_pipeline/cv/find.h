#pragma once
#include <utility>
#include <vector>
#include <opencv2/core/core.hpp>
#include "cv/clean.h"
#include "mathocr.h"

namespace mathocr {

// Ink that belongs together, usually one symbol.
struct Piece {
    Kind kind = Kind::Glyph;
    cv::Rect box;
    double area = 0, length = 0, width = 0, angle = 0;  // along and across its longest direction; angle in degrees, 0 = level
    double pen = 0;                                     // thickness of its thickest stroke
    int label = 0;
    std::vector<int> labels;  // of every piece that was joined into this one
    bool gone = false;
    bool line = false;  // a long line that was cut loose, or a faint minus; its ink isn't in the page's labels
    cv::Rect clip;      // after a split: only the ink in here is its own
};

// A photo, cut into pieces.
struct Page {
    Clean clean;
    cv::Mat labels;
    std::vector<Piece> pieces;
    double digit = 0;  // typical height of a digit

    explicit Page(const cv::Mat& rgb);

    std::vector<uint8_t> image(const Piece& p) const;  // what the CNN sees
    bool close(const Piece& a, const Piece& b, double far) const;  // are they less than `far` pixels apart?
    Piece joined(const Piece& a, const Piece& b) const;
    std::vector<int> thinColumns(const Piece& p, size_t most) const;  // good places to split it: `most` by ink, `most` by outline
    std::pair<Piece, Piece> split(const Piece& p, int x) const;
    Symbol symbol(const Piece& p) const;

private:
    cv::Mat mask(const Piece& p, const cv::Rect& roi) const;
};

}  // namespace mathocr
