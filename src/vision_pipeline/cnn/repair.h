#pragma once
#include <array>
#include <functional>
#include <vector>
#include "cnn/net.h"
#include "cv/find.h"

namespace mathocr {

using Scores = std::array<float, kClassCount>;  // the probability of every class
using Classify = std::function<Scores(const std::vector<uint8_t>& image)>;

struct Named {
    Piece piece;
    Scores scores;  // glyphs only
};

// Names every piece. On the way it joins broken digits and splits touching ones, where the CNN is clearly surer of the result.
std::vector<Named> repair(const Page& page, const Classify& classify);

}  // namespace mathocr
