#pragma once
#include <vector>
#include "cnn/net.h"
#include "token.h"
#include "cv/find.h"

namespace mathocr {

// Component 2: names every symbol on a page.
std::vector<Token> recognize(const Page& page, const SymbolNet& net);

}  // namespace mathocr
