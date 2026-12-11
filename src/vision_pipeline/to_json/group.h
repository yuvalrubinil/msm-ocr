#pragma once
#include <vector>
#include "mathocr.h"
#include "token.h"

namespace mathocr {

std::vector<Exercise> group(const std::vector<Token>& tokens);

}  // namespace mathocr
